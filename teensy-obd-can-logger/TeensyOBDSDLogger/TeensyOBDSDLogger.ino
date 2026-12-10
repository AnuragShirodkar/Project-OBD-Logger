#include <FlexCAN_T4.h>
#include <SD.h>
#include <Wire.h>
#include <Adafruit_SSD1306.h>
#include "DiagnosticCore.h"
#include "TraceFormat.h"
#include "Config.h"
#include "CaptureRing.h"
#include "ReceivePipeline.h"
#include "CaptureTimer.h"
#include <new>
#include <util/atomic.h>
#include "RunControl.h"
#include "Discovery.h"
#include "Mode4Feedback.h"
#include "LogRotation.h"
#include "Readiness.h"
#include "StoragePaths.h"
#include "CanRecording.h"
#include "UsbUpdateProtocol.h"
#include "UpdatePreparation.h"
#include "ModeSelection.h"
#include "AscComments.h"
#include "LogTimebase.h"
#include "CommunicationRecovery.h"
#include "RoundDelay.h"
#include "ExitConfirmation.h"
#include "ObdLinkStatus.h"
#include "AutomaticRequests.h"
#include "ObdTextFormat.h"
#include "src/mtp/SdExitGuard.h"
#include "TimeoutTiming.h"
automatic::TimeoutTiming timeoutTiming;
constexpr char FIRMWARE_VERSION[]=SKIDRIVE_FIRMWARE_VERSION;
automatic::CanStopGuard canStopGuard;
bool firmwareUpdateRequested=false;
automatic::Mode4Feedback mode4Feedback;
Adafruit_SSD1306 oled(128,32,&Wire,-1);
bool oledReady=false;
uint8_t oledAddress=0;
uint32_t lastObdReplyAt=0;
bool obdReplySeen=false;
bool connectionProbe=false, probeNeeded=false;
unsigned missedProbes=0;
uint32_t lastContact=0;
const char *stopDisplay="Stopped";
const char *lastStopReason="none";
automatic::Discovery discovery;
bool discoveryStarted=false;
bool watchSnapshot=false,snapshotProbe=false,snapshotFound=false;
uint32_t lastSnapshotCheck=0;
bool automaticScanWaiting=false;
uint32_t nextAutomaticScan=0;
uint8_t traceRequestBytes[7]={};size_t traceRequestLength=0;
uint32_t traceRequestAt=0;
bool traceExchangeShown=false;
#if !defined(USB_MTPDISK_SERIAL) || TEENSYDUINO < 160
#error "Select Teensy 1.62.0 and USB Type: Serial + MTP Disk (Experimental)"
#endif
automatic::Config config;
automatic::Schedule schedule;
automatic::RoundDelay roundDelay;
bool scheduledRequest=false,scheduledLast=false;
uint32_t completedRounds=0;
bool modeKnown=false,configurationRejected=false;
bool canMode(){return config.mode==automatic::OperatingMode::Can;}
bool configGood=false, running=false, finished=false, closing=false, completedClean=false;
uint32_t runStart=0, setupAt=0, summaryAt=0;
bool responseSeen=false;
constexpr unsigned MODE4_BUTTON_PIN=40;
bool stopRequested=false,sdMounted=false,fileTransferActive=false;
// Snapshot before CAN starts; count successful writes without scanning FAT during capture.
uint64_t storageTotal=0,storageUsed=0;
extern "C" char loggerName[SKIDRIVE_DEVICE_ID_CAPACITY];
unsigned nextLogIndex=1;
uint32_t configFingerprint=2166136261u;
automatic::UserButton userButton;
automatic::ModeSelection modeSelection;
automatic::ExitConfirmation exitConfirmation;
bool menuAfterClose=false;
bool namedConfigs=false,obdConfigPresent=false,canConfigPresent=false;
bool switchRequested=false,switchToCan=false;
bool sdMode=false,sdAccessRequested=false;
bool sdExitPending=false;
bool legacyConfigAvailable=false,legacyConfigCan=false;
bool communicationLost=false,rediscoveryRequested=false;
uint32_t nextConnectionProbe=0;
uint32_t communicationGaps=0;
bool canQuiet=false;
automatic::CommunicationRecovery communicationRecovery;
bool storageDirectoriesGood=false;
automatic::AscComments ascComments;
bool mode4Requested=false;
// MTP debug output must not block on an unattended serial console.
class SilentStream:public Stream {
public:
  int available() override{return 0;} int read() override{return -1;}
  int peek() override{return -1;} void flush() override{}
  size_t write(uint8_t) override{return 1;}
} mtpDebug;
// CAN1 default pins: TX=22, RX=23. TLE9371VSJ STB is grounded externally.
FlexCAN_T4<CAN1, RX_SIZE_256, TX_SIZE_16> can;
File obdfile;
obd::Address addressing;
uint32_t configuredRate=500000, transaction=0;
bool ready=false, transactionEnded=false, sdGood=false;
bool canStarted=false, finalSummary=false;
volatile bool captureEnabled=false;
uint32_t flushAt=0;

// ISR only copies frames. Never perform SD or USB work inside the interrupt.
struct Captured { CAN_message_t frame; uint64_t atUs; uint32_t ms,sequence; };
bool popCapture(Captured &c); // Keep Arduino's generated prototypes after the type.
automatic::CaptureClock captureClock;
automatic::CaptureTimer captureTimer;
bool captureTimerReady=false;
automatic::LogTimebase logTimebase;
volatile bool canFrameSeen=false;
volatile uint32_t lastCanFrameAt=0;
uint64_t captureNowUs(){
  uint64_t value;
  ATOMIC_BLOCK(ATOMIC_RESTORESTATE){value=captureClock.sample(captureTimer.now());}
  return value;
}
bool logTimeReady(){bool ready;ATOMIC_BLOCK(ATOMIC_RESTORESTATE){ready=logTimebase.ready();}return ready;}
uint32_t logMilliseconds(uint32_t when){
  uint32_t result;ATOMIC_BLOCK(ATOMIC_RESTORESTATE){result=logTimebase.milliseconds(when);}return result;
}
bool logElapsed(uint64_t when,uint64_t &elapsed){
  bool valid;ATOMIC_BLOCK(ATOMIC_RESTORESTATE){valid=logTimebase.elapsed(when,elapsed);}return valid;
}
constexpr uint32_t CAPTURE_CAPACITY=65536;
constexpr uint32_t STAGING_CAPACITY=2048;
Captured stagingMemory[STAGING_CAPACITY]; // DTCM, never PSRAM or DMA memory.
automatic::ReceivePipeline<Captured> capturePipeline;
Captured *captureMemory=nullptr;
volatile uint32_t captureDrops=0, captureSeen=0, capturePeak=0, hardwareOverruns=0;
volatile uint32_t stagingPeak=0;
// Durations include preemption, not the delay from bus arrival to ISR entry.
volatile uint32_t canIsrMaxCycles=0,canIsrEntries=0;
volatile uint32_t canIsrMaxUs=0,canIsrClockDisagreements=0,canIsrMaxPasses=0;
volatile uint32_t firstOverrunUs=0,firstOverrunFlags=0,firstOverrunEsr=0;
uint32_t txCriticalMaxCycles=0,loopMaxGapUs=0,lastLoopUs=0;
bool loopTimingStarted=false;
uint32_t capturePending(){return capturePipeline.pending();}
void transferCapture(){
  capturePipeline.transfer(512);
  const uint32_t used=capturePipeline.buffered();
  if(used>capturePeak)capturePeak=used;
}
uint32_t reportedCaptureDrops=0, captureDrained=0;
struct LogLine {char text[320];uint32_t reserveBytes;};
LogLine emergencyLog[64];
LogLine *logQueue=emergencyLog;
unsigned logCapacity=64,logHead=0,logTail=0,logCount=0,logPeak=0;
uint32_t logDrops=0,consoleDrops=0,reportedLogDrops=0;
char obdBatch[8192];size_t obdBatchUsed=0;
uint32_t sdWrites=0,sdWriteMaxUs=0,sdFailures=0,sdBytesUnwritten=0;
char consoleQueue[32768];
unsigned consoleHead=0,consoleTail=0,consoleCount=0;
bool loggingFault=false;
bool canFooterWritten=false;
char obdName[48]={};
void queueConsole(const char *s);
// First fragment reserves the entire logical line before file rotation.
void obdWriteReserved(const char *text,size_t reserved){
  size_t remaining=strlen(text);
  do{
    if(logCount==logCapacity){++logDrops;loggingFault=true;return;}
    LogLine &line=logQueue[logHead];
    const size_t n=remaining<sizeof(line.text)-1?remaining:sizeof(line.text)-1;
    memcpy(line.text,text,n);line.text[n]=0;line.reserveBytes=reserved;reserved=0;
    logHead=(logHead+1)%logCapacity;++logCount;if(logCount>logPeak)logPeak=logCount;
    text+=n;remaining-=n;
  }while(remaining);
}
void obdWrite(const char *text){obdWriteReserved(text,strlen(text));}
void exchangeWrite(const char *text){
  if(canMode())ascComments.write(text,obdWrite);
  else obdWrite(text);
}
void obdStatus(const char *text,uint32_t id=0){
  const char *prefix=logTimeReady()?(canMode()?"// ":""):(canMode()?"// PRE_START power_on_ms ":"PRE_START power_on_ms ");
  char line[180];if(id)snprintf(line,sizeof line,"%s%7lu  %s %03lX\n",prefix,(unsigned long)logMilliseconds(millis()),text,(unsigned long)id);
  else snprintf(line,sizeof line,"%s%7lu  %s\n",prefix,(unsigned long)logMilliseconds(millis()),text);
  obdWrite(line);
}

void queueConsole(const char *s) {
  size_t n=strlen(s);
  if(!Serial)return;
  if(n>sizeof(consoleQueue)-consoleCount){++consoleDrops;return;}
  for(size_t i=0;i<n;++i){
    consoleQueue[consoleHead]=s[i];consoleHead=(consoleHead+1)%sizeof(consoleQueue);++consoleCount;
  }
}
void pumpConsole(){
  if(!Serial){consoleHead=consoleTail=consoleCount=0;return;}
  unsigned available=Serial.availableForWrite();
  unsigned n=consoleCount;
  if(n>available)n=available;
  if(n>sizeof(consoleQueue)-consoleTail)n=sizeof(consoleQueue)-consoleTail;
  if(n){size_t wrote=Serial.write((const uint8_t*)consoleQueue+consoleTail,n);
    consoleTail=(consoleTail+wrote)%sizeof(consoleQueue);consoleCount-=wrote;}
}
void recordAt(uint32_t when,const char *kind,uint32_t id,const char *text){
  char line[320];
  const char *prefix=logTimeReady()?(canMode()?"// ":""):(canMode()?"// PRE_START power_on_ms ":"PRE_START power_on_ms ");
  when=logMilliseconds(when);
  if(id)snprintf(line,sizeof line,"%s%7lu  %s  %03lX  %s\n",prefix,(unsigned long)when,kind,(unsigned long)id,text?text:"");
  else snprintf(line,sizeof line,"%s%7lu  %s  %s\n",prefix,(unsigned long)when,kind,text?text:"");
  // Keep the readable trace free of periodic scheduler/debug records.
  // Preserve faults, button actions, and final health counters in the sole log.
  if(closing||strstr(kind,"ERROR")||strstr(kind,"FAILED")||strstr(kind,"OVERFLOW")||strstr(kind,"OVERRUN")||!strcmp(kind,"BUS_OFF")||!strncmp(kind,"AUTO_",5)||!strncmp(kind,"COMM_",5)||!strncmp(kind,"EXIT_",5)||!strncmp(kind,"ROUND_",6)||!strncmp(kind,"MODE04_",7)||!strncmp(kind,"PID_FILTER",10))obdWrite(line);
  else queueConsole(line);
}
void note(const char *kind,const char *text){recordAt(millis(),kind,0,text);}
void finishTimeoutTiming(uint32_t at,bool hasNext){
  const auto &t=timeoutTiming;
  if(t.report(at)){
    char request[15]={},next[16]="none",line[300];
    for(unsigned i=0;i<t.length;++i)snprintf(request+2*i,3,"%02X",t.request[i]);
    if(hasNext)snprintf(next,sizeof next,"%lu",(unsigned long)logMilliseconds(at));
    snprintf(line,sizeof line,"%7lu  TIMEOUT_TIMING  request=%s due_ms=%lu handled_ms=%lu next_submit_ms=%s checked_late_ms=%lu rx_peak_after_due=%lu tick_blocked_checks=%lu sd_write_ms_after_due=%lu round_wait=%u\n",
      (unsigned long)logMilliseconds(at),request,(unsigned long)logMilliseconds(t.start+t.window),
      (unsigned long)logMilliseconds(t.handled),next,(unsigned long)t.lateMs(t.handled),
      (unsigned long)t.queuedPeak,(unsigned long)t.blockedChecks,(unsigned long)t.writeMs,unsigned(t.roundWait));
    obdWrite(line);
  }
  timeoutTiming.tracking=timeoutTiming.timedOut=false;
}
void raw(const char *kind,const obd::Frame &f,uint32_t when){
  const uint64_t captured=captureNowUs();
  if(!strcmp(kind,"TX_SUBMIT")){logTimebase.start(captured,when);traceRequestAt=when;}
  uint64_t elapsed=0;if(!logElapsed(captured,elapsed))return;
  char line[128];
  if(automatic::formatObdCan(line,sizeof line,"TX",f.extended,f.id,elapsed/1000,false,f.len,f.data))obdWrite(line);
  else {note("OBD_TX_FORMAT_ERROR","Invalid outgoing CAN frame");loggingFault=true;}
}
bool openLogSegment();
bool writeHeaders();
bool writeLogFooter(bool finalClosure){
  if(canFooterWritten)return true;
  char footer[automatic::OBD_TEXT_FOOTER_RESERVE+1];
  const char *text=automatic::CAN_ASC_END;
  size_t n=automatic::CAN_ASC_END_SIZE;
  if(!canMode()){
    uint64_t elapsed=0;const bool anchored=logElapsed(captureNowUs(),elapsed);
    if(!automatic::formatObdTextFooter(footer,sizeof footer,anchored?elapsed/1000:millis(),finalClosure,!anchored))return false;
    text=footer;n=strlen(text);
  }
  const size_t written=obdfile.write((const uint8_t*)text,n);
  storageUsed+=written;
  if(written!=n){sdBytesUnwritten+=n-written;return false;}
  canFooterWritten=true;return true;
}
// Rotate before a batch would cross the cap, including during a long exchange.
// Capture interrupts remain enabled; queued data is written to the new segment.
void prepareLogBatch(size_t pending){
  const size_t reserve=canMode()?automatic::CAN_ASC_END_SIZE:automatic::OBD_TEXT_FOOTER_RESERVE;
  if(!sdGood||!pending||!automatic::needsLogRotation(obdfile.size(),pending+reserve))return;
  if(!writeLogFooter(false)){
    ++sdFailures;sdGood=false;loggingFault=true;queueConsole("LOG_ROTATION_FOOTER_FAILED\n");return;
  }
  obdfile.flush();
  if(obdfile.getWriteError()){
    ++sdFailures;sdGood=false;loggingFault=true;queueConsole("LOG_ROTATION_FLUSH_FAILED\n");return;
  }
  obdfile.close();sdGood=openLogSegment();
  if(sdGood)sdGood=writeHeaders();
  if(!sdGood){++sdFailures;loggingFault=true;queueConsole("LOG_ROTATION_FAILED\n");return;}
  queueConsole("LOG_SEGMENT_START ");queueConsole(obdName);queueConsole("\n");
}
void writeFileBatch(File &file,char *buffer,size_t &used){
  if(!used)return;
  if(sdGood){
    transferCapture();
    uint32_t writeStartMs=millis();
    uint32_t start=captureTimer.now();size_t written=file.write((const uint8_t*)buffer,used);
    timeoutTiming.observeWrite(writeStartMs,millis());
    storageUsed+=written;
    uint32_t elapsed=captureTimer.now()-start;++sdWrites;if(elapsed>sdWriteMaxUs)sdWriteMaxUs=elapsed;
    transferCapture();
    if(written!=used){sdBytesUnwritten+=used-written;++sdFailures;sdGood=false;loggingFault=true;queueConsole("SD_WRITE_FAILED; data incomplete\n");}
  }else sdBytesUnwritten+=used;
  used=0;
}
void writeBatch(){prepareLogBatch(obdBatchUsed);writeFileBatch(obdfile,obdBatch,obdBatchUsed);}
bool fileWriteError(){return obdfile.getWriteError();}
void flushFiles(){obdfile.flush();}
void closeFiles(){obdfile.close();}
bool writeHeaders(){
  char header[1200];
  const bool valid=canMode()?
    automatic::formatCanAscHeader(header,sizeof header,FIRMWARE_VERSION,loggerName,obdName,
                                  config.bitrate,configFingerprint,true):
    automatic::formatObdTextHeader(header,sizeof header,FIRMWARE_VERSION,loggerName,obdName,
      config.bitrate,configFingerprint,config.address.extended,config.address.tx,config.address.rx,
      config.automaticRequests,config.count,config.roundDelaySec);
  if(!valid)return false;
  size_t n=strlen(header),written=obdfile.write((const uint8_t*)header,n);
  storageUsed+=written;if(written!=n)return false;
  return true;
}
void pumpLog(){
  if(!logCount)return;
  const LogLine &entry=logQueue[logTail];
  const char *line=entry.text;size_t n=strlen(line);
  if(!canMode()&&entry.reserveBytes&&
     automatic::needsObdGroupRotation(obdfile.size(),obdBatchUsed,entry.reserveBytes)){
    writeBatch();prepareLogBatch(entry.reserveBytes);
  }
  if(obdBatchUsed+n>sizeof(obdBatch))writeBatch();
  memcpy(obdBatch+obdBatchUsed,line,n);obdBatchUsed+=n;
  queueConsole(line);
  logTail=(logTail+1)%logCapacity;--logCount;
  if(obdBatchUsed>=4096)writeBatch();
}
void onCan(const CAN_message_t &f){
  if(!captureEnabled)return;
  Captured c;c.frame=f;c.atUs=captureNowUs();c.ms=millis();c.sequence=++captureSeen;
  if(canMode()){logTimebase.start(c.atUs,c.ms);lastCanFrameAt=c.ms;canFrameSeen=true;}
  if(f.flags.overrun)++hardwareOverruns;
  if(!capturePipeline.stage(c)){++captureDrops;return;}
  uint32_t used=capturePipeline.staged();if(used>stagingPeak)stagingPeak=used;
}
bool popCapture(Captured &c){return capturePipeline.pop(c);}
bool txPending(){
  for(unsigned i=8;i<16;++i)
    if(FLEXCAN_get_code(FLEXCANb_MBn_CS(CAN1,i))==FLEXCAN_MB_CODE_TX_ONCE)return true;
  return false;
}
// Observe FIFO overflow BEFORE FlexCAN_T4 clears it without setting msg.flags.overrun.
void captureCanInterrupt(){
  const uint32_t startUs=captureTimer.now();
  const uint32_t startCycles=ARM_DWT_CYCCNT;
  ++canIsrEntries;
  unsigned passes=0;
  // The bundled library removes one FIFO frame per call. Drain a bounded burst
  // instead of relying only on repeated NVIC entry while a FIFO backlog builds.
  do{
    const uint32_t flags=FLEXCANb_IFLAG1(CAN1);
    if(flags&FLEXCAN_IFLAG1_BUF7I){
      if(captureEnabled){
        if(!hardwareOverruns){
          firstOverrunUs=captureTimer.now();
          firstOverrunFlags=flags;
          firstOverrunEsr=FLEXCANb_ESR1(CAN1);
        }
        ++hardwareOverruns;
      }
      FLEXCANb_IFLAG1(CAN1)=FLEXCAN_IFLAG1_BUF7I;
    }
    flexcan_isr_can1();
    ++passes;
  }while(passes<8&&(FLEXCANb_IFLAG1(CAN1)&FLEXCAN_IFLAG1_BUF5I));
  const uint32_t elapsed=ARM_DWT_CYCCNT-startCycles;
  const uint32_t elapsedUs=captureTimer.now()-startUs;
  if(elapsed>canIsrMaxCycles)canIsrMaxCycles=elapsed;
  if(elapsedUs>canIsrMaxUs)canIsrMaxUs=elapsedUs;
  if(passes>canIsrMaxPasses)canIsrMaxPasses=passes;
  const uint32_t cycleUs=elapsed/(F_CPU_ACTUAL/1000000u);
  if((cycleUs>elapsedUs?cycleUs-elapsedUs:elapsedUs-cycleUs)>100)++canIsrClockDisagreements;
}
void configureCan(uint32_t rate,bool listen){
  ready=false;
  can.begin();can.setMaxMB(16);can.setBaudRate(rate,LISTEN_ONLY);
  can.enableFIFO();can.setFIFOFilter(ACCEPT_ALL);
  can.onReceive(onCan);
  attachInterruptVector(IRQ_CAN1,captureCanInterrupt);
  NVIC_SET_PRIORITY(IRQ_CAN1,64); // Above default USB/SD priority 128; below SysTick 32.
  can.enableFIFOInterrupt();
  if(!listen)can.setBaudRate(rate,TX);
  configuredRate=rate;ready=!listen;
}
const char *nrcName(uint8_t code){
  switch(code){
    case 0x10:return "generalReject";case 0x11:return "serviceNotSupported";
    case 0x12:return "subFunctionNotSupported";case 0x13:return "incorrectLengthOrFormat";
    case 0x21:return "busyRepeatRequest";case 0x22:return "conditionsNotCorrect";
    case 0x31:return "requestOutOfRange";case 0x33:return "securityAccessDenied";
    case 0x78:return "responsePending";default:return "unmapped NRC; retain raw value";
  }
}
void markCommunicationLost(const char *reason){
  if(!communicationLost){
    communicationLost=true;nextConnectionProbe=millis()+1000;
    note("COMM_LOST",reason);
  }
}
void traceExchangeRequest(uint32_t now){
  if(!traceRequestLength)return;
  obd::traceRequest(exchangeWrite,logMilliseconds(now),traceRequestBytes,traceRequestLength);
  automatic::traceObdPayload(obdWriteReserved,"TX",addressing.tx,logMilliseconds(traceRequestAt),traceRequestBytes,traceRequestLength);
  traceExchangeShown=true;
}
class HardwareSink:public obd::Sink{
public:
  bool send(const obd::Frame &f)override{
    if(canMode() || !configGood || !ready || !sdGood || loggingFault)return false;
    CAN_message_t msg;msg.id=f.id;msg.flags.extended=f.extended;msg.len=f.len;
    memcpy(msg.buf,f.data,8);msg.seq=false;
    // Check and write an inactive mailbox atomically: never enter library TX queue.
    int accepted=0;

    noInterrupts();
    const uint32_t criticalStart=ARM_DWT_CYCCNT;
    for(unsigned i=8;i<16;++i){
      if(FLEXCAN_get_code(FLEXCANb_MBn_CS(CAN1,i))==FLEXCAN_MB_CODE_TX_INACTIVE){
        accepted=can.write((FLEXCAN_MAILBOX)i,msg);break;
      }
    }
    const uint32_t criticalCycles=ARM_DWT_CYCCNT-criticalStart;
    if(criticalCycles>txCriticalMaxCycles)txCriticalMaxCycles=criticalCycles;
    interrupts();
    if(accepted==1){
      const uint32_t submitted=millis();
      raw(f.data[0]==0x30?"FLOW_TX_SUBMIT":"TX_SUBMIT",f,submitted);
      if(f.data[0]!=0x30)finishTimeoutTiming(submitted,true);
      return true;
    }
    note("TX_FAILED","No free hardware mailbox");return false;
  }
  void event(const char *kind,uint32_t id,const uint8_t *p,size_t n)override{
    if(n&&(!strcmp(kind,"POSITIVE")||!strcmp(kind,"NEGATIVE")||!strcmp(kind,"RESPONSE_PENDING"))){
      lastContact=millis();missedProbes=0;probeNeeded=false;
      lastObdReplyAt=lastContact;obdReplySeen=true;
      if(communicationLost){
        communicationLost=false;rediscoveryRequested=true;
        note("COMM_RECOVERED","Valid ECU contact; discovery will refresh after this transaction");
      }
    }
    if(!strcmp(kind,"NO_RESPONSE_TIMEOUT")){
      timeoutTiming.timedOut=true;timeoutTiming.handled=millis();
      if(connectionProbe)++missedProbes;
      if(uint32_t(millis()-lastContact)>=5000)probeNeeded=true;
    }
    if(!strcmp(kind,"REQUEST_END")){
      connectionProbe=false;
      if(!timeoutTiming.timedOut)timeoutTiming.tracking=false;
    }
    if(!strcmp(kind,"CANCELLED"))timeoutTiming.tracking=false;
    if(mode4Feedback.active){
      if(!strcmp(kind,"REQUEST_END")||!strcmp(kind,"CANCELLED")){
        if(!strcmp(kind,"CANCELLED"))mode4Feedback.observe(kind,id,p,n);
        bool ok=mode4Feedback.finish(millis());
        note(ok?"MODE04_CONFIRMED":"MODE04_NOT_CONFIRMED",ok?
          "All expected ECUs replied 44":
          "Rejected, missing/invalid reply, cancelled, or unknown ECU inventory; check per-ECU trace");
      }else {
        mode4Feedback.observe(kind,id,p,n);
        if(!strcmp(kind,"POSITIVE")||!strcmp(kind,"NEGATIVE")||!strcmp(kind,"RESPONSE_PENDING"))
          recordAt(millis(),"MODE04_ECU",id,kind);
      }
    }
    if(n&&(!strcmp(kind,"POSITIVE")||!strcmp(kind,"NEGATIVE")||!strcmp(kind,"RESPONSE_PENDING")))responseSeen=true;
    if(!n){
      if(!strcmp(kind,"REQUEST_END")){
        if(!traceExchangeShown)traceExchangeRequest(millis());
        exchangeWrite("\n");
      }else {
        if(!strcmp(kind,"NO_RESPONSE_TIMEOUT"))traceExchangeRequest(millis());
        recordAt(millis(),kind,id,"");obdStatus(kind,id);
      }
    }
    if(n){
      if(strcmp(kind,"POSITIVE")&&strcmp(kind,"NEGATIVE")&&strcmp(kind,"RESPONSE_PENDING"))obdStatus(kind,id);
      if(discovery.busy()){
        bool known=false;for(size_t i=0;i<discovery.count;++i)if(discovery.ecus[i].id==id)known=true;
        if(!known){char line[100];snprintf(line,sizeof line,"%7lu  ECU %u detected, Identifier %03lX\n",(unsigned long)logMilliseconds(millis()),unsigned(discovery.count),(unsigned long)id);exchangeWrite(line);}
      }
      traceExchangeRequest(millis());
      automatic::traceObdPayload(obdWriteReserved,"RX",id,logMilliseconds(millis()),p,n);
      exchangeWrite("\n");
    }
    if(discovery.busy()&&n&&(!strcmp(kind,"POSITIVE")||!strcmp(kind,"NEGATIVE")||!strcmp(kind,"RESPONSE_PENDING")))
      if(!discovery.observe(id))recordAt(millis(),"DISCOVERY_OVERFLOW",id,"ECU inventory capacity exceeded");
    if(n==3 && p[0]==0x7F){recordAt(millis(),"NRC",id,nrcName(p[2]));obdStatus(nrcName(p[2]),id);}
    if(!strcmp(kind,"POSITIVE")){
      if(snapshotProbe&&n==5&&p[0]==0x42&&p[1]==2&&p[2]==0){
        discovery.recordSnapshot(id,p,n);
        if(p[3]||p[4])snapshotFound=true;
      }
      obd::traceReadiness(exchangeWrite,id,p,n);
      if(discovery.busy()){
        if(discovery.probingSnapshot()){
          if(discovery.receive(id,p,n))recordAt(millis(),"FREEZE_FRAME_00",id,(p[3]||p[4])?"Saved":"No stored frame");
        }else if(discovery.receive(id,p,n))recordAt(millis(),"DISCOVERY_MAP",id,"Validated support bitmap stored");
        else recordAt(millis(),"DISCOVERY_INVALID",id,"Support bitmap not stored; malformed or ECU capacity exceeded");
      }
    }
    // Diagnostic completion never resets the receive controller.
    if(!strcmp(kind,"REQUEST_END")||!strcmp(kind,"CANCELLED"))transactionEnded=true;
  }
} sink;
obd::DiagnosticCore diagnostics(sink);
void beginCommunicationRecovery(const char *reason){
  if(closing||finished||communicationRecovery.active())return;
  markCommunicationLost(reason);
  roundDelay.reset();scheduledRequest=scheduledLast=false;
  snapshotProbe=snapshotFound=false;
  diagnostics.cancel();transactionEnded=false;
  if(mode4Requested){mode4Requested=false;mode4Feedback.finish(millis());note("MODE04_CANCELLED","Communication lost; require a new user hold after recovery");}
  noInterrupts();captureEnabled=false;
  const uint32_t flags=canStarted?FLEXCANb_IFLAG1(CAN1):0;interrupts();
  communicationRecovery.begin(canStarted,millis());
  if(canStarted){can.disableFIFOInterrupt();FLEXCANb_MCR(CAN1)|=FLEXCAN_MCR_FRZ|FLEXCAN_MCR_HALT;}
  ++communicationGaps;
  char message[160];snprintf(message,sizeof message,"reason=%s fifo_pending=%u; controller restart may omit bus frames; software queues retained",reason,unsigned((flags&FLEXCAN_IFLAG1_BUF5I)!=0));
  note("COMM_CAPTURE_GAP",message);
}
void pollCommunicationRecovery(){
  if(!communicationRecovery.active()||closing||finished)return;
  communicationRecovery.poll(!canStarted||(FLEXCANb_MCR(CAN1)&FLEXCAN_MCR_FRZ_ACK),millis());
  if(communicationRecovery.failed()){
    loggingFault=true;note("COMM_RECOVERY_FAILED","CAN halt acknowledgement timed out; restart required");
    stopRun("CAN recovery hardware failure; select SD or restart");return;
  }
  if(communicationRecovery.canRestart(capturePending()==0)){
    configureCan(config.bitrate,canMode());canStarted=true;
    captureEnabled=!canMode()||running;
    communicationRecovery.resumed();nextConnectionProbe=millis()+1000;
    note("COMM_REARMED",canMode()?"Listen-only capture rearmed; SD remains hidden":"CAN rearmed; retry connection probe every 1000 ms; SD remains hidden");
  }
}
bool startRequest(const uint8_t *p,size_t n){
  if(canMode()||!configGood)return false;
  uint32_t now=millis();
  uint32_t expected[8];size_t count=snapshotProbe?0:discovery.expected(p,n,expected,true);
  char detail[100];snprintf(detail,sizeof detail,"min_gap_ms=0 initial_timeout_ms=70 expected_ecus=%u early_completion=%u",unsigned(count),unsigned(count>0||addressing.rx!=0));
  note("REQUEST_TIMING",detail);
  memcpy(traceRequestBytes,p,n);traceRequestLength=n;traceRequestAt=now;traceExchangeShown=false;
  if(!diagnostics.start(p,n,addressing,now,expected,count))return false;
  timeoutTiming.begin(now,config.responseTimeout,p,uint8_t(n));
  return true;
}

void exposeSD(){
  if(fileTransferActive||!sdMounted)return;
  // Called only after the logger's SD handle is closed; MTP owns file access now.
  MTP.addFilesystem(SD,"SD card");MTP.reset();fileTransferActive=true;
}
bool openLogSegment(){
  for(;nextLogIndex<1000000;++nextLogIndex){
    if(!automatic::formatLogPath(obdName,sizeof obdName,nextLogIndex,loggerName,canMode()))return false;
    if(!automatic::logSequenceUsed(SD,obdName,canMode())){
      obdfile=SD.open(obdName,FILE_WRITE);++nextLogIndex;
      if(obdfile){canFooterWritten=false;return true;}
      closeFiles();return false;
    }
  }
  return false;
}
// Stage 1: report and quiesce only; no flash programming command is enabled.
void updateStatus(){
  char reply[768];
  const char *state=finished?(completedClean?"ready":"failed"):closing?"preparing":"not_prepared";
  const automatic::UsbUpdateSnapshot snapshot={loggerName,FIRMWARE_VERSION,
    sdMode?"sd":modeKnown?automatic::modeName(config.mode):"unknown",state,sdMounted,oledReady,
    loggingFault,sdFailures,logDrops,captureDrops,canStarted?FLEXCANb_ESR1(CAN1):0,lastStopReason};
  if(automatic::formatUsbUpdateReply(reply,sizeof reply,snapshot))queueConsole(reply);
  else queueConsole("UPDATE_REPLY_FORMAT_ERROR\n");
}
void startSelectedMode(bool passiveCan);
void enterSdMode(){
  exitConfirmation.dismiss();menuAfterClose=false;
  modeSelection.active=false;sdAccessRequested=true;switchRequested=false;
  if(!finished){
    if(!automatic::idleMediaSafe(canStarted,bool(obdfile),capturePending(),logCount,obdBatchUsed)){
      stopRequested=true;return;
    }
    canStopGuard.begin(false,millis());finished=true;completedClean=sdMounted;
    lastStopReason="SD access selected before recording";
    if(!sdMounted)loggingFault=true;
  }
  sdMode=true;exposeSD();
}
void openModeMenu(){
  exitConfirmation.dismiss();
  const bool healthy=!loggingFault&&(!finished||completedClean)&&!fileTransferActive;
  const bool allowCan=healthy&&sdMounted&&storageDirectoriesGood&&
    (canConfigPresent||(!namedConfigs&&legacyConfigAvailable&&legacyConfigCan));
  const bool allowObd=healthy&&sdMounted&&storageDirectoriesGood&&
    (obdConfigPresent||(!namedConfigs&&legacyConfigAvailable&&!legacyConfigCan));
  modeSelection.begin(allowCan,allowObd);
  queueConsole("SELECT_MODE SD; short press cycles SD/CAN/OBD; hold 1 second to confirm\n");
}
void pollUserButton(){
  const uint32_t now=millis();
  const unsigned events=userButton.update(digitalRead(MODE4_BUTTON_PIN)==LOW,now,modeSelection.active||exitConfirmation.active);
  if(fileTransferActive&&sdMode&&!firmwareUpdateRequested){
    if(sdExitPending){
      if(events&automatic::UserButton::ShortPress){sdExitPending=false;cancelMtpReturnToMenu();}
      return;
    }
    if(exitConfirmation.active){
      const auto result=exitConfirmation.update(events,userButton.holding(),now);
      if(result==automatic::ExitConfirmation::ConfirmExit){
        sdExitPending=true;requestMtpReturnToMenu();
        queueConsole("SD_EXIT_WAIT; finish file copies; returning to selection after USB is idle\n");
      }
    }else if(events&automatic::UserButton::ShortPress){
      exitConfirmation.begin(now);
      queueConsole("EXIT_SD; finish file copies; NO default, tap changes, hold 1 second confirms\n");
    }
    return;
  }
  if(exitConfirmation.active){
    if(closing||finished||stopRequested||firmwareUpdateRequested||loggingFault||!sdGood){
      exitConfirmation.dismiss();return; // A real fault/stop overrides the overlay.
    }
    const auto result=exitConfirmation.update(events,userButton.holding(),now);
    if(events&automatic::UserButton::ShortPress)
      note("EXIT_CHOICE",exitConfirmation.yes?"YES selected; hold 1 second to confirm":"NO selected; hold 1 second to keep recording");
    if(result==automatic::ExitConfirmation::ConfirmExit){
      menuAfterClose=true;switchRequested=false;sdAccessRequested=false;stopRequested=true;
      note("EXIT_CONFIRMED","Saving and closing before returning to CAN/OBD/SD selection");
    }else if(result==automatic::ExitConfirmation::Cancel||result==automatic::ExitConfirmation::Timeout){
      note(result==automatic::ExitConfirmation::Timeout?"EXIT_TIMEOUT":"EXIT_CANCELLED",
        "Warning dismissed; existing recording and round timing continue");
    }
    return; // Never also dispatch a consumed hold as Mode 04 or a menu choice.
  }
  if(modeSelection.active){
    const bool confirmed=modeSelection.update(events);
    if(events&automatic::UserButton::ShortPress){
      queueConsole("SELECT_MODE ");queueConsole(automatic::menuModeName(modeSelection.choice));queueConsole("; hold 1 second to confirm\n");
    }
    if(confirmed){
      if(modeSelection.choice==automatic::MenuMode::Sd)enterSdMode();
      else if(loggingFault||(finished&&!completedClean)){openModeMenu();note("MODE_SWITCH_BLOCKED","Select SD or restart after integrity failure");}
      else {
        const bool targetCan=modeSelection.choice==automatic::MenuMode::Can;
        if(!canStarted&&!configGood)startSelectedMode(targetCan);
        else if(finished)startSelectedMode(targetCan);
        else if(targetCan!=canMode()){
          switchToCan=targetCan;switchRequested=true;stopRequested=true;
          note("MODE_SWITCH_REQUESTED",targetCan?"Saving before CAN mode":"Saving before OBD mode");
        }
      }
    }
    return; // Consume confirmation here: no Mode 04 or switch on this hold/release.
  }
  if((closing&&!finished)||(stopRequested&&!finished)||firmwareUpdateRequested||fileTransferActive)return;
  if(events&automatic::UserButton::ShortPress){
    if(configGood&&!finished&&!stopRequested&&!loggingFault){
      exitConfirmation.begin(now);
      note("EXIT_WARNING","Exit logging? NO selected; tap toggles; hold 1 second confirms; idle 10 seconds cancels");
    }else openModeMenu();
    return;
  }
  if(!configGood||finished)return;
  if(!canMode()&&(events&automatic::UserButton::Pressed))note("MODE04_PRESSED","Hold 2 seconds to clear; short release asks whether to exit logging");
  if(!canMode()&&(events&automatic::UserButton::LongPress)){
    if(!stopRequested&&!communicationLost&&!communicationRecovery.active()&&!mode4Requested&&!mode4Feedback.occupied()){
      mode4Requested=true;mode4Feedback.queued();
      note("MODE04_QUEUED",running?"Will send after current transaction":"Will send after startup/discovery completes");
    }else note("MODE04_IGNORED","Stopping or request/feedback already active");
  }
}
void pollStop(){
  pollUserButton();
  static char command[32];static unsigned length=0;static bool overflow=false;
  for(unsigned i=0;i<32&&Serial.available();++i){
    int c=Serial.read();
    if(c=='\n'||c=='\r'){
      command[length]=0;
      if(!overflow&&(!strcmp(command,"stop")||!strcmp(command,"close"))){enterSdMode();}
      if(!overflow && (!strcmp(command,"device_info") || !strcmp(command,"update_status")))updateStatus();
      if(!overflow && !strcmp(command,"prepare_update")){
        sdExitPending=false;cancelMtpReturnToMenu();
        exitConfirmation.dismiss();menuAfterClose=false;
        modeSelection.active=false;
        switchRequested=false;
        firmwareUpdateRequested=true;
        sdAccessRequested=true;
        if(!canStarted&&!configGood)enterSdMode();
        stopRequested=true;
        if(!finished&&!closing)stopRun("Firmware update preparation");
        updateStatus();
      }
      length=0;overflow=false;
    }else if(length<sizeof(command)-1)command[length++]=char(c);else overflow=true;
  }
}
void loadConfiguration(const char *configPath,bool enforceMode,bool passiveCan){
    configGood=false;configFingerprint=2166136261u;
    config=automatic::Config();
    File file=SD.open(configPath,FILE_READ);
    queueConsole("CONFIG_PATH ");queueConsole(configPath);queueConsole("\n");
    const char *reason="Missing selected configuration";
    if(file&&!file.isDirectory()&&automatic::configSizeAllowed(file.size())){
      while(file.available()){int b=file.read();if(b<0)break;configFingerprint=(configFingerprint^uint8_t(b))*16777619u;}
      file.seek(0);
      JsonDocument document;
      DeserializationError result=deserializeJson(document,file,DeserializationOption::NestingLimit(4));
      if(result)reason=result==DeserializationError::NoMemory?"Insufficient JSON parser memory":"Invalid JSON syntax";
      else {
        configGood=automatic::parseConfig(document.as<JsonVariantConst>(),config,reason);
        while(file.available()){
          int ch=file.read();
          if(ch!=' '&&ch!='\t'&&ch!='\r'&&ch!='\n'){configGood=false;reason="Trailing data after JSON";break;}
        }
      }
    }else if(file)reason=file.isDirectory()?"config.json is a directory":"config.json exceeds 32768 bytes";
    if(file)file.close();
    if(configGood&&enforceMode&&canMode()!=passiveCan){configGood=false;reason="Configuration mode does not match its filename";}
    modeKnown=configGood;
    if(!configGood){
      note("CONFIG_ERROR",reason);
      configurationRejected=true;loggingFault=true;
      lastStopReason="Configuration missing or invalid; no CAN activity";
    }
}
void resetRunState(){
  // Called only before first capture, or after a clean halt/drain/close.
  // Never reset the hardware timestamp source or the USB device identity.
  noInterrupts();captureEnabled=false;interrupts();
  logTimebase.reset();
  configGood=modeKnown=configurationRejected=running=finished=closing=completedClean=false;
  loggingFault=false;
  ready=sdGood=canStarted=finalSummary=stopRequested=false;
  firmwareUpdateRequested=false;switchRequested=false;sdMode=sdAccessRequested=false;
  sdExitPending=false;
  exitConfirmation.dismiss();menuAfterClose=false;
  communicationLost=rediscoveryRequested=canQuiet=false;nextConnectionProbe=communicationGaps=0;
  communicationRecovery=automatic::CommunicationRecovery();
  watchSnapshot=snapshotProbe=snapshotFound=false;
  roundDelay.reset();scheduledRequest=scheduledLast=false;completedRounds=0;
  mode4Requested=false;mode4Feedback=automatic::Mode4Feedback();
  discovery=automatic::Discovery();schedule=automatic::Schedule();
  canStopGuard=automatic::CanStopGuard();
  discoveryStarted=connectionProbe=probeNeeded=obdReplySeen=responseSeen=transactionEnded=false;
  automaticScanWaiting=false;nextAutomaticScan=0;
  missedProbes=0;lastContact=lastObdReplyAt=0;
  traceRequestLength=0;traceExchangeShown=false;transaction=0;
  stopDisplay="Stopped";lastStopReason="none";ascComments=automatic::AscComments();
  canFrameSeen=false;lastCanFrameAt=0;canFooterWritten=false;
  captureDrops=captureSeen=capturePeak=hardwareOverruns=stagingPeak=0;
  canIsrMaxCycles=canIsrEntries=canIsrMaxUs=canIsrClockDisagreements=canIsrMaxPasses=0;
  firstOverrunUs=firstOverrunFlags=firstOverrunEsr=0;
  txCriticalMaxCycles=loopMaxGapUs=0;loopTimingStarted=false;
  reportedCaptureDrops=captureDrained=0;
  logHead=logTail=logCount=logPeak=0;logDrops=reportedLogDrops=consoleDrops=0;
  obdBatchUsed=0;sdWrites=sdWriteMaxUs=sdFailures=sdBytesUnwritten=0;
  nextLogIndex=1;obdName[0]=0;summaryAt=flushAt=millis();
  if(captureMemory)capturePipeline.begin(stagingMemory,STAGING_CAPACITY,captureMemory,CAPTURE_CAPACITY);
}
void startSelectedMode(bool passiveCan){
  if(fileTransferActive)return; // The host owns exposed storage until restart.
  resetRunState();
  const char *path=namedConfigs?automatic::modeConfigPath(passiveCan):automatic::configPath(SD);
  if(sdMounted&&storageDirectoriesGood)loadConfiguration(path,true,passiveCan);
  else {loggingFault=true;lastStopReason="SD card or required folders unavailable";}
  if(configGood && sdMounted && storageDirectoriesGood && openLogSegment())sdGood=writeHeaders();
  if(!sdGood)queueConsole("SD_INIT_FAILED; requests disabled\n");
  if(configGood&&!captureTimerReady){
    note("CAPTURE_TIMER_ERROR","GPT2 unavailable or PERCLK unexpected; CAN disabled");
    configGood=false;loggingFault=true;lastStopReason="Capture timer unavailable";
  }
  if(configGood&&!captureMemory){
    captureMemory=static_cast<Captured*>(extmem_malloc(sizeof(Captured)*CAPTURE_CAPACITY));
    LogLine *largeLog=static_cast<LogLine*>(extmem_malloc(sizeof(LogLine)*4096));
    // extmem_malloc can fall back to internal RAM: verify actual external addresses.
    bool memoryGood=captureMemory&&largeLog&&
      ((uintptr_t(captureMemory)>>28)==7)&&((uintptr_t(largeLog)>>28)==7);
    if(!memoryGood){
      if(captureMemory)extmem_free(captureMemory);
      if(largeLog)extmem_free(largeLog);
      captureMemory=nullptr;configGood=false;loggingFault=true;
      note("PSRAM_ERROR","External RAM unavailable; no CAN traffic transmitted");
    }else{
      for(uint32_t i=0;i<CAPTURE_CAPACITY;++i)new(captureMemory+i) Captured{};
      for(unsigned i=0;i<4096;++i)new(largeLog+i) LogLine{};
      for(unsigned i=0;i<logCount;++i)largeLog[i]=logQueue[(logTail+i)%logCapacity];
      logQueue=largeLog;logTail=0;logHead=logCount;logCapacity=4096;
      capturePipeline.begin(stagingMemory,STAGING_CAPACITY,captureMemory,CAPTURE_CAPACITY);
      note("BUFFERS","DTCM ISR stage=2048 frames; PSRAM RX=65536 frames; log=4096 lines; timestamp=GPT2_1MHz");
    }
  }
  if(configGood&&captureMemory)capturePipeline.begin(stagingMemory,STAGING_CAPACITY,captureMemory,CAPTURE_CAPACITY);
  if(configGood&&sdGood){
    addressing=config.address;configuredRate=config.bitrate;
    diagnostics.setResponseWindow(config.responseTimeout);
    diagnostics.setFixedInitialWindow(true);
    captureEnabled=!canMode();configureCan(config.bitrate,canMode());canStarted=true;
    note("CAPTURE_START",canMode()?"Listen-only; capture begins after startup delay; no diagnostic traffic":
      "ACK enabled; diagnostic requests delayed; no resets during polling");
    note("CONFIG_OK","SD configuration accepted; stop/close supported; startup delay begins");
    char b[120];
    if(canMode())snprintf(b,sizeof b,"mode=can listen_only=1 bitrate=%lu startup_ms=%lu duration_ms=%lu",
      (unsigned long)config.bitrate,(unsigned long)config.startup,(unsigned long)config.duration);
    else snprintf(b,sizeof b,"jobs=%u startup_ms=%lu duration_ms=%lu response_window_ms=%lu TX=%08lX RX=%08lX",
      unsigned(config.count),(unsigned long)config.startup,(unsigned long)config.duration,
      (unsigned long)config.responseTimeout,(unsigned long)addressing.tx,(unsigned long)addressing.rx);
    note("CONFIG",b);
  }
  setupAt=millis();
  if(!configGood||!sdGood){closing=true;canStopGuard.begin(canStarted,millis());}
}
void setup(){
  captureTimerReady=captureTimer.begin();
  Serial.begin(115200);pinMode(MODE4_BUTTON_PIN,INPUT_PULLUP);
  MTP.PrintStream(&mtpDebug);MTP.begin();Wire.begin();
  for(uint8_t address=0x3C;address<=0x3D;++address){
    Wire.beginTransmission(address);
    if(Wire.endTransmission()==0){
      oledAddress=address;oledReady=oled.begin(SSD1306_SWITCHCAPVCC,address,false,false);
      Wire.setClock(400000);break;
    }
  }
  sdMounted=SD.begin(BUILTIN_SDCARD);
  if(sdMounted){
    storageTotal=SD.totalSize();storageUsed=SD.usedSize();
    storageDirectoriesGood=automatic::ensureDirectory(SD,automatic::CONFIG_DIRECTORY)&&
      automatic::ensureDirectory(SD,automatic::OBD_LOG_DIRECTORY)&&
      automatic::ensureDirectory(SD,automatic::CAN_LOG_DIRECTORY);
    if(!storageDirectoriesGood)queueConsole("SD_DIRECTORY_ERROR; CONFIG/OBD_LOG/CAN_LOG unavailable\n");
    obdConfigPresent=SD.exists(automatic::OBD_CONFIG_PATH);
    canConfigPresent=SD.exists(automatic::CAN_CONFIG_PATH);
    namedConfigs=obdConfigPresent||canConfigPresent;
    if(!namedConfigs){
      File legacy=SD.open(automatic::configPath(SD),FILE_READ);
      if(legacy&&!legacy.isDirectory()&&automatic::configSizeAllowed(legacy.size())){
        JsonDocument document;automatic::Config candidate;const char *reason=nullptr;
        if(!deserializeJson(document,legacy,DeserializationOption::NestingLimit(4))&&
           automatic::parseConfig(document.as<JsonVariantConst>(),candidate,reason)){
          legacyConfigAvailable=true;legacyConfigCan=candidate.mode==automatic::OperatingMode::Can;
        }
      }
      if(legacy)legacy.close();
    }
  }
  openModeMenu();
}
void summary(){
  char b[160];
  snprintf(b,sizeof b,"controller_restart_gaps=%lu communication_lost=%u; gap markers are separate from queue drops",
    (unsigned long)communicationGaps,unsigned(communicationLost));note("COMM_STATUS",b);
  snprintf(b,sizeof b,"RXdrops=%lu logDrops=%lu consoleDrops=%lu",(unsigned long)captureDrops,(unsigned long)logDrops,(unsigned long)consoleDrops);
  note("STATUS",b);
  snprintf(b,sizeof b,"seen=%lu drained=%lu buffered=%lu peak=%lu capacity=%lu hw_overruns=%lu",
    (unsigned long)captureSeen,(unsigned long)captureDrained,(unsigned long)capturePending(),
    (unsigned long)capturePeak,(unsigned long)CAPTURE_CAPACITY,(unsigned long)hardwareOverruns);
  note("CAPTURE_STATUS",b);
  snprintf(b,sizeof b,"buffered=%lu peak=%lu capacity=%lu psram_buffered=%lu; overflow counted in RXdrops",
    (unsigned long)capturePipeline.staged(),(unsigned long)stagingPeak,(unsigned long)STAGING_CAPACITY,
    (unsigned long)capturePipeline.buffered());
  note("RX_STAGING",b);
  snprintf(b,sizeof b,"log_peak=%u log_capacity=%u write_calls=%lu max_write_us=%lu write_failures=%lu unwritten_bytes=%lu",
    logPeak,logCapacity,(unsigned long)sdWrites,(unsigned long)sdWriteMaxUs,(unsigned long)sdFailures,(unsigned long)sdBytesUnwritten);
  note("SD_STATUS",b);
  snprintf(b,sizeof b,"cpu_hz=%lu isr_count=%lu max_isr_cycles=%lu max_tx_mask_cycles=%lu max_loop_gap_us=%lu",
    (unsigned long)F_CPU_ACTUAL,(unsigned long)canIsrEntries,(unsigned long)canIsrMaxCycles,
    (unsigned long)txCriticalMaxCycles,(unsigned long)loopMaxGapUs);
  note("CAN_TIMING",b);
  snprintf(b,sizeof b,"source=GPT2_1MHz max_isr_us=%lu clock_disagreements=%lu max_drain_passes=%lu irq_priority=64",
    (unsigned long)canIsrMaxUs,(unsigned long)canIsrClockDisagreements,(unsigned long)canIsrMaxPasses);
  note("CAPTURE_TIMING",b);
  if(hardwareOverruns){
    snprintf(b,sizeof b,"first_us=%lu flags=%08lX esr=%08lX",
      (unsigned long)firstOverrunUs,(unsigned long)firstOverrunFlags,(unsigned long)firstOverrunEsr);
    note("CAN_OVERRUN_DETAIL",b);
  }
  for(size_t i=0;i<config.count;++i){auto &j=config.jobs[i];
    snprintf(b,sizeof b,"job=%u mode=%02X enabled=%u submitted=%lu; sequential polling, no per-job interval",
      unsigned(i+1),j.bytes[0],unsigned(j.enabled),(unsigned long)j.sent);
    note("SCHEDULE",b);
  }
}
void stopRun(const char *reason){
  if(closing||finished)return;
  finishTimeoutTiming(millis(),false);
  exitConfirmation.dismiss();
  lastStopReason=reason;
  roundDelay.reset();scheduledRequest=scheduledLast=false;
  if(mode4Requested){note("MODE04_CANCELLED","Queued manual request cancelled by stop/fault");mode4Requested=false;mode4Feedback.finish(millis());}
  running=false;ready=false;diagnostics.cancel();transactionEnded=false;
  noInterrupts();captureEnabled=false;uint32_t boundaryFlags=canStarted?FLEXCANb_IFLAG1(CAN1):0;interrupts();
  canStopGuard.begin(canStarted,millis());
  if(canStarted){
    can.disableFIFOInterrupt();
    // Halt the controller instead of leaving an unacknowledged TX retrying.
    // No RX reset or queue purge: software-captured frames still drain below.
    FLEXCANb_MCR(CAN1)|=FLEXCAN_MCR_FRZ|FLEXCAN_MCR_HALT;
  }
  if(canMode())closing=true; // Persist the capture-boundary/FIFO-pending note in ASC.
  char boundary[120];snprintf(boundary,sizeof boundary,"fifo_pending=%u; capture ends here; later bus traffic excluded; draining software queue",
    unsigned((boundaryFlags&FLEXCAN_IFLAG1_BUF5I)!=0));note("CAPTURE_STOP",boundary);
  note("STOP",reason);obdStatus(reason);closing=true;
}
// One short I2C transaction per loop. A failed OLED is disabled until restart.
bool finishDisplayTransfer(){
  if(Wire.endTransmission()==0)return true;
  oledReady=false;
  queueConsole("OLED_IO_FAILED; display disabled; recording continues\n");
  if(!finished)obdStatus("OLED_IO_FAILED");
  return false;
}
void drawDisplayBadge(int x,int width,const char *text){
  const int textWidth=6*strlen(text)-1;
  oled.fillRoundRect(x,0,width,9,2,SSD1306_WHITE);
  oled.setTextColor(SSD1306_BLACK);
  oled.setCursor(x+(width-textWidth)/2,1);oled.print(text);
  oled.setTextColor(SSD1306_WHITE);
}
void updateDisplay(){
  const uint32_t now=millis();
  mode4Feedback.update(now);
  if(!oledReady)return;

  static uint16_t sent=512;
  static uint32_t lastDraw=0;
  static bool firstDraw=true;
  static bool splashStarted=false;
  static uint32_t splashAt=0;
  static bool statusCycleStarted=false,showFirmwareBadge=true;
  static uint32_t statusCycleAt=0;
  static uint8_t pulsePosition=0;

  // Keep the framebuffer unchanged until the whole image has been transferred.
  if(sent<512){
    Wire.beginTransmission(oledAddress);
    Wire.write(uint8_t(0x40));
    Wire.write(oled.getBuffer()+sent,16);
    if(finishDisplayTransfer())sent+=16;
    return;
  }
  if(!firstDraw && uint32_t(now-lastDraw)<100)return;
  firstDraw=false;lastDraw=now;
  if(!splashStarted){splashAt=now;splashStarted=true;}

  const bool recentReply=canMode()?automatic::canTrafficRecent(canFrameSeen,lastCanFrameAt,now):
    automatic::obdReplyRecent(obdReplySeen,lastObdReplyAt,now);
  const bool intentionalWait=!canMode()&&running&&roundDelay.paused()&&!communicationLost;
  // No measurement reply for five seconds can trigger a probe, but does not
  // prove link loss. Require failed probes or actual controller recovery.
  const bool lost=!canMode()&&automatic::obdLinkLost(missedProbes,communicationLost,communicationRecovery.active());
  const bool fault=loggingFault || (closing&&!configGood) ||
    (finished&&!completedClean);
  const bool flowing=recentReply && !intentionalWait && !automaticScanWaiting && !closing && !finished && !fault;

  const bool linkError=configGood&&!closing&&!finished&&
    (communicationLost||communicationRecovery.active()||(canMode()&&running&&!recentReply)||lost);
  const char *badge=(fault||linkError)?"ERROR":sdMode?"USB":flowing?"LIVE":"WAIT";

  const char *status=running?"RECORDING":"CONNECTING";
  if(config.automaticRequests&&automaticScanWaiting)status="NO PIDS";
  char roundStatus[24];
  if(intentionalWait){
    if(roundDelay.needsSave())status="SAVING";
    else {snprintf(roundStatus,sizeof roundStatus,"WAIT %lus",(unsigned long)roundDelay.remainingSeconds(now));status=roundStatus;}
  }
  if(!canMode()&&!closing && !finished){
    if(userButton.holdPending()&&!modeSelection.active&&!exitConfirmation.active)status="HOLD CLEAR";
    if(mode4Feedback.phase==automatic::Mode4Feedback::Waiting)status="CLEAR WAIT";
    if(mode4Feedback.phase==automatic::Mode4Feedback::Success)status="CLEAR OK";
    if(mode4Feedback.phase==automatic::Mode4Feedback::Failure)status="CLEAR FAIL";
    if(lost||communicationLost||communicationRecovery.active())status="LINK LOST";
  }
  if(canMode()&&!closing&&!finished)status=running?(recentReply?"RECORDING":"NO TRAFFIC"):"STARTING";
  if(closing)status=switchRequested?"SWITCHING":"SAVING";
  if(menuAfterClose&&stopRequested&&!finished)status="SAVING";
  if(finished)status=lost?"LINK LOST":fileTransferActive?"SD ACCESS":"STOPPED";
  if(firmwareUpdateRequested&&finished&&completedClean)status="UPDATE READY";
  if(fault)status=sdMounted?"LOG ERROR":"NO SD CARD";
  if(configurationRejected)status="CONFIG ERROR";
  if(sdMode)status=fileTransferActive?"SD ACCESS":"NO SD CARD";
  if(sdExitPending)status="USB BUSY";

  oled.clearDisplay();
  oled.setTextWrap(false);
  oled.setTextColor(SSD1306_WHITE);
  oled.setTextSize(1);
  // Keep the startup snapshot plus successful writes. A FAT free-space scan
  // here can stall USB control responses; host edits are reflected after reset.
  char storage[10];
  if(!sdMounted)snprintf(storage,sizeof storage,"SD:NO");
  else if(!storageTotal)snprintf(storage,sizeof storage,"SD:--");
  else {
    // Approximate while recording: filesystem allocation overhead is not counted.
    const unsigned percent=storageUsed>=storageTotal?100:unsigned(storageUsed*100/storageTotal);
    snprintf(storage,sizeof storage,"SD:%u%%",percent);
  }
  // Branding has no delay(): reception and logging continue during this screen.
  // Faults take precedence immediately instead of being hidden by the splash.
  const bool showSplash=!fault&&uint32_t(now-splashAt)<1500;
  if(exitConfirmation.active&&(!fault||sdMode)){
    drawDisplayBadge(0,25,sdMode?"SD":canMode()?"CAN":"OBD");
    drawDisplayBadge(39,32,userButton.holding()?"HOLD":"EXIT");drawDisplayBadge(85,43,storage);
    oled.setCursor(25,11);oled.print(sdMode?"Copies done?":"Exit logging?");
    oled.drawRoundRect(exitConfirmation.yes?65:12,20,45,12,2,SSD1306_WHITE);
    oled.setCursor(29,22);oled.print("NO");oled.setCursor(79,22);oled.print("YES");
  }else if(modeSelection.active){
    drawDisplayBadge(0,25,"SEL");
    drawDisplayBadge(40,28,userButton.holding()?"HOLD":"1s");drawDisplayBadge(85,43,storage);
    // Fixed label positions; only the outline moves with the selected mode.
    // Leave a clear gap below the top badges and keep the frame inside 128x32.
    const int frameX=modeSelection.choice==automatic::MenuMode::Can?0:
      modeSelection.choice==automatic::MenuMode::Obd?44:88;
    oled.drawRoundRect(frameX,11,40,20,3,SSD1306_WHITE);
    oled.setTextSize(2);oled.setCursor(3,14);oled.print("CAN");
    oled.setCursor(47,14);oled.print("OBD");oled.setCursor(96,14);oled.print("SD");
    if(!modeSelection.available(automatic::MenuMode::Can))oled.drawLine(3,20,36,20,SSD1306_WHITE);
    if(!modeSelection.available(automatic::MenuMode::Obd))oled.drawLine(47,20,80,20,SSD1306_WHITE);
  }else if(showSplash){
    oled.setTextSize(2);oled.setCursor(16,1);oled.print(SKIDRIVE_PRODUCT);
    const char *numericId=skidriveNumericId(loggerName);
    if(!numericId)numericId="?";
    char identity[24];snprintf(identity,sizeof identity,"ID:%s",numericId);
    oled.setTextSize(1);oled.setCursor((128-6*strlen(identity))/2,21);oled.print(identity);
  }else{
    // Only the right badge alternates; the mode and activity stay visible.
    // Elapsed-time arithmetic survives millis() wrap, without blocking capture.
    if(!statusCycleStarted){statusCycleStarted=true;statusCycleAt=now;}
    const uint32_t periods=uint32_t(now-statusCycleAt)/2000;
    if(periods){
      statusCycleAt+=periods*2000;
      if(periods&1)showFirmwareBadge=!showFirmwareBadge;
    }
    // Balance the activity badge between mode and storage with equal blank gaps.
    // Even widths keep both gaps identical on this integer-pixel display.
    drawDisplayBadge(0,25,sdMode?"SD":modeKnown?(canMode()?"CAN":"OBD"):"---");
    const int activityWidth=max(26,int(6*strlen(badge)+4));
    const int activityX=25+(85-25-activityWidth)/2;
    drawDisplayBadge(activityX,activityWidth,badge);
    drawDisplayBadge(85,43,showFirmwareBadge?SKIDRIVE_FIRMWARE_BADGE:storage);
    const unsigned statusScale=strlen(status)>10?1:2;
    oled.setTextSize(statusScale);
    oled.setCursor((128-6*statusScale*strlen(status))/2,12);oled.print(status);
    oled.setTextSize(1);
    // Traveling bright pulse over a dotted track. Hold its exact position on loss.
    if(flowing)pulsePosition=uint8_t((pulsePosition+4)%128);
    for(int x=0;x<128;x+=4)oled.drawPixel(x,30,SSD1306_WHITE);
    if(canMode()?canFrameSeen:obdReplySeen){
      for(int x=0;x<128;++x){
        const uint8_t distance=uint8_t((x+128-pulsePosition)%128);
        if(distance<20)oled.drawPixel(x,30,SSD1306_WHITE);
        if(distance>=7 && distance<=12){
          oled.drawPixel(x,29,SSD1306_WHITE);
          oled.drawPixel(x,31,SSD1306_WHITE);
        }
      }
    }
  }

  // Select the complete 128x32 framebuffer in horizontal addressing mode.
  const uint8_t commands[]={0x00,0x20,0x00,0x21,0,127,0x22,0,3};
  Wire.beginTransmission(oledAddress);
  Wire.write(commands,sizeof(commands));
  if(finishDisplayTransfer())sent=0;
}

void loop(){
  captureNowUs(); // Extend the independent 1 MHz counter even on a silent bus.
  const uint32_t loopNow=captureTimer.now();
  if(loopTimingStarted){
    const uint32_t gap=loopNow-lastLoopUs;
    if(gap>loopMaxGapUs)loopMaxGapUs=gap;
  }
  lastLoopUs=loopNow;loopTimingStarted=true;
  transferCapture();
  pollStop();
  if(stopRequested&&!closing&&!finished&&!diagnostics.busy())
    stopRun(sdAccessRequested?"SD access selected":menuAfterClose?"User confirmed exit to menu":switchRequested?"Mode switch requested":"User requested stop");
  pollCommunicationRecovery();
  if(modeSelection.active&&!configGood&&!closing){
    updateDisplay();pumpConsole();MTP.loop();return;
  }
  if(canStopGuard.waiting()){
    canStopGuard.poll(!canStarted||(FLEXCANb_MCR(CAN1)&FLEXCAN_MCR_FRZ_ACK),millis());
    if(canStopGuard.failed()){
      loggingFault=true;lastStopReason="CAN controller stop timeout; reset required";
      note("CAN_STOP_FAILED",lastStopReason);
    }else if(canStopGuard.safe())note("CAN_STOPPED","Hardware freeze acknowledged; no further CAN transmissions");
  }
  pumpConsole();
  updateDisplay();
  if(finished){pumpConsole();MTP.loop();pumpConsole();return;}
  Captured c;
  if(configGood){
    transferCapture();
    if(timeoutTiming.tracking)timeoutTiming.observeQueue(millis(),capturePending(),false);
    // Reserve space for decoded messages; RX remains buffered during slow SD writes.
    for(unsigned i=0;i<128&&logCount<logCapacity-512&&popCapture(c);++i){
      obd::Frame f={};f.id=c.frame.id;f.extended=c.frame.flags.extended;f.len=c.frame.len;
      memcpy(f.data,c.frame.buf,8);
      if(canMode()||addressing.accepts(f)){
        char line[128];
        uint64_t elapsed=0;
        if(!logElapsed(c.atUs,elapsed)){
          // Preserve pre-request matching traffic without inventing a zero or
          // underflowed ASC time before the first OBD request establishes zero.
          obd::traceCan(exchangeWrite,"PRE_REQUEST_RX_POWER_ON",f.extended,f.id,c.ms,f.data,f.len,c.frame.flags.remote);
        }else if(canMode()?
          automatic::formatCanAsc(line,sizeof line,elapsed,f.id,f.extended,c.frame.flags.remote,f.len,f.data):
          automatic::formatObdCan(line,sizeof line,"RX",f.extended,f.id,elapsed/1000,c.frame.flags.remote,f.len,f.data)){
          obdWrite(line);
        }else {note("CAN_FRAME_INVALID","Classical CAN ID/DLC cannot be represented");loggingFault=true;}
      } // OBD keeps matching raw frames, including late/unmatched/malformed ones.
      ++captureDrained;
      if(c.frame.flags.overrun){note("CAN_OVERRUN","Hardware receive overrun");loggingFault=true;}
      if(!canMode()&&!closing&&!c.frame.flags.remote)diagnostics.receive(f,c.ms);
    }
    if(captureDrops!=reportedCaptureDrops){reportedCaptureDrops=captureDrops;note("RX_QUEUE_OVERFLOW","Capture lost");loggingFault=true;}
    if(logDrops!=reportedLogDrops){reportedLogDrops=logDrops;queueConsole("LOG_QUEUE_OVERFLOW\n");}
  }
  if(configGood&&!closing&&!communicationRecovery.active()){
    // error() also reports normal TX/RX state transitions: only flag actual error bits/counters.
    CAN_error_t e;
    for(unsigned i=0;i<8&&can.error(e,false);++i){
      if((e.ESR1&0xFC00u)||e.TX_ERR_COUNTER||e.RX_ERR_COUNTER||((e.ESR1>>4)&3u)){
        char b[100];snprintf(b,sizeof b,"ESR=%08lX ECR=%04X TXerr=%u RXerr=%u",(unsigned long)e.ESR1,e.ECR,e.TX_ERR_COUNTER,e.RX_ERR_COUNTER);
        note("CAN_ERROR",b);
      }
    }
    if(hardwareOverruns){loggingFault=true;}
    if(((FLEXCANb_ESR1(CAN1)>>4)&3u)>=2u){note("BUS_OFF","Communication recovery; no automatic SD access");beginCommunicationRecovery("CAN bus-off");}
    if(loggingFault||!sdGood)stopRun("Logging or CAN failure; reset required");
    else if(communicationRecovery.active()){} // Drain/log first; main loop polls halt acknowledgement.
    else if(canMode()){
      uint32_t now;
      automatic::PassiveAction action;
      // A quiet bus is an activity error, never an SD-mode transition.
      ATOMIC_BLOCK(ATOMIC_RESTORESTATE){
        now=millis();
        action=automatic::passiveAction(running,stopRequested,setupAt,runStart,now,config.startup,config.duration,
                                       canFrameSeen,lastCanFrameAt);
      }
      if(action==automatic::PassiveAction::StopUser)stopRun(menuAfterClose?"User confirmed exit to menu":switchRequested?"Mode switch requested":"User requested stop");
      else if(action==automatic::PassiveAction::Start){
        runStart=now;running=true;captureEnabled=true;
        note("RUN_START","Classical CAN listen-only; no requests, acknowledgements or error frames");
      }else if(action==automatic::PassiveAction::StopDuration){
        stopRun("Configured duration finished");
      }
      if(running){
        const bool quiet=!automatic::canTrafficRecent(canFrameSeen,lastCanFrameAt,now);
        if(quiet!=canQuiet){canQuiet=quiet;note(quiet?"COMM_NO_TRAFFIC":"COMM_TRAFFIC_RETURNED",quiet?"Capture stays armed; no automatic SD access":"CAN receive activity resumed in the same log");}
        if(!quiet&&communicationLost){communicationLost=false;note("COMM_RECOVERED","CAN traffic returned");}
      }
      if(running&&uint32_t(now-summaryAt)>=1000){summaryAt=now;summary();}
    }
    else {
      if(stopRequested&&!running&&!diagnostics.busy())stopRun(menuAfterClose?"User confirmed exit to menu":switchRequested?"Mode switch requested":"User stopped during startup/discovery");
      const uint32_t pending=capturePending(),checkedAt=millis();
      if(timeoutTiming.tracking)timeoutTiming.observeQueue(checkedAt,pending,true);
      if(!pending)diagnostics.tick(checkedAt);
      if(transactionEnded){
        transactionEnded=false;
        if(txPending()){
          // A missing acknowledgement ends communication, not SD integrity.
          // Freeze acknowledgement + complete queue drain/flush still gate ready.
          beginCommunicationRecovery("Transmission unconfirmed");
          note("TX_UNCONFIRMED","Rearming controller; keep current mode/log; not a successful ECU exchange");
        }else if(snapshotProbe){
          snapshotProbe=false;
          if(snapshotFound&&!closing){
            watchSnapshot=false;discovery.refreshSnapshotMaps();
            note("FREEZE_FRAME_FOUND","Stored frame 00 detected; refreshing Mode 02 support");
          }
          snapshotFound=false;
        }else if(discovery.busy()&&!closing){
          bool refresh=discovery.refreshingMaps();
          discovery.finishTransaction();
          if(refresh&&!discovery.busy())automatic::enableSnapshotJobs(discovery,config);
        }
        else if(scheduledRequest&&!closing){
          if(scheduledLast){
            ++completedRounds;
            char b[96];snprintf(b,sizeof b,"round=%lu delay_sec=%lu; completed attempts include timeout/negative results",
              (unsigned long)completedRounds,(unsigned long)config.roundDelaySec);
            note("ROUND_COMPLETE",b);
            roundDelay.complete(config.roundDelaySec);
          }
          scheduledRequest=scheduledLast=false;
        }
        if(rediscoveryRequested&&!communicationRecovery.active()&&!closing){
          rediscoveryRequested=false;running=false;discoveryStarted=false;discovery=automatic::Discovery();
          automaticScanWaiting=false;nextAutomaticScan=0;
          if(config.automaticRequests)config.count=0;
          setupAt=millis()-config.startup;
          for(size_t i=0;i<config.count;++i)config.jobs[i].enabled=true;
        }
      }
      uint32_t now=millis();
      if(!closing&&!running&&!stopRequested&&!communicationLost&&!communicationRecovery.active()&&uint32_t(now-setupAt)>=config.startup&&
         (!automaticScanWaiting||int32_t(now-nextAutomaticScan)>=0)){
        if(!discoveryStarted){
          automaticScanWaiting=false;
          discoveryStarted=true;discovery.begin(false);obdStatus("Connecting...");
          note("DISCOVERY_START","Modes 01/02(frame 00)/06/09; at most two attempts per range; collecting expected-responder maps");
        }
        if(discovery.busy()){
          if(!diagnostics.busy()&&capturePending()==0){
            uint8_t request[3];size_t length=discovery.request(request);++transaction;
            char b[96];snprintf(b,sizeof b,"mode=%02X range=%02X attempt=%u",request[0],request[1],discovery.attemptNumber());
            note("DISCOVERY_SEND",b);
            if(!startRequest(request,length))beginCommunicationRecovery("Discovery transmission failed");
          }
        }else {
          char b[140];snprintf(b,sizeof b,"ECUs=%u overflow=%u; maps used for early completion and conservative PID filtering",unsigned(discovery.count),unsigned(discovery.overflow));note("DISCOVERY_DONE",b);
          if(!discovery.count)note("DISCOVERY_UNKNOWN","No valid support maps; absence is not proof of unsupported data");
          watchSnapshot=discovery.allSnapshotsEmpty();
          bool automaticReady=true;
          if(config.automaticRequests){
            const auto result=automatic::buildAutomaticRequests(discovery,config.jobs,automatic::MAX_AUTO_REQUESTS,config.count);
            automaticReady=result==automatic::AutoRequestResult::Ready||(watchSnapshot&&result==automatic::AutoRequestResult::NoEvidence);
            if(result==automatic::AutoRequestResult::CapacityExceeded||result==automatic::AutoRequestResult::ScanActive){
              loggingFault=true;note("AUTO_POLL_FAILED","Generated request list could not be built completely; no truncation permitted");
              stopRun("Automatic request generation failed");
            }else if(!automaticReady){
              automaticScanWaiting=true;nextAutomaticScan=millis()+5000;discoveryStarted=false;
              note("AUTO_POLL_EMPTY","No confirmed supported identifiers; no guessed PID requests; retry discovery in 5 seconds");
            }else {
              snprintf(b,sizeof b,"generated=%u capacity=%u; modes 01/02(frame 00)/06/09; one job per advertised identifier; inventory_overflow=%u",
                unsigned(config.count),unsigned(automatic::MAX_AUTO_REQUESTS),unsigned(discovery.overflow));
              note("AUTO_POLL_READY",b);
              if(discovery.overflow)note("AUTO_DISCOVERY_INCOMPLETE","More than 8 responders; polling known positive evidence only; list is not a complete vehicle inventory");
            }
          }
          if(automaticReady&&!closing){
            // Automatic entries already have positive evidence. Avoid emitting an
            // ECU-by-job debug matrix for a potentially 992-entry generated list.
            if(!config.automaticRequests)for(size_t e=0;e<discovery.count;++e)for(size_t j=0;j<config.count;++j){
              const auto &job=config.jobs[j];auto support=discovery.support(e,job.bytes[0],job.length>1?job.bytes[1]:0,job.length>2?job.bytes[2]:0);
              snprintf(b,sizeof b,"job=%u mode=%02X identifier=%02X frame=%02X status=%s",unsigned(j+1),job.bytes[0],job.length>1?job.bytes[1]:0,job.length>2?job.bytes[2]:0,automatic::Discovery::name(support));
              recordAt(millis(),"DISCOVERY_SUPPORT",discovery.ecus[e].id,b);
            }
            size_t enabledCount=0;
            for(size_t j=0;j<config.count;++j){
              auto &job=config.jobs[j];auto support=discovery.requestSupport(job.bytes,job.length);
              const bool emptySnapshot=discovery.skipEmptySnapshot(job.bytes,job.length);
              const bool periodicCheck=watchSnapshot&&job.length==3&&job.bytes[0]==2&&job.bytes[1]==2&&job.bytes[2]==0;
              job.enabled=!periodicCheck&&!emptySnapshot&&support!=automatic::Discovery::Unsupported;
              if(job.enabled)++enabledCount;
              snprintf(b,sizeof b,"job=%u mode=%02X identifier=%02X frame=%02X action=%s reason=%s",
                unsigned(j+1),job.bytes[0],job.length>1?job.bytes[1]:0,job.length>2?job.bytes[2]:0,
                job.enabled?"KEEP":"SKIP",periodicCheck?"PERIODIC_FRAME_CHECK":emptySnapshot?"NO_STORED_FRAME_00":config.automaticRequests?"AUTO_CONFIRMED_MAP":support==automatic::Discovery::Unsupported?"ALL_DISCOVERED_ECUS_UNSUPPORTED":automatic::Discovery::name(support));
              note("PID_FILTER",b);
            }
            snprintf(b,sizeof b,"%s=%u enabled=%u skipped=%u; %s",
              config.automaticRequests?"generated":"configured",unsigned(config.count),unsigned(enabledCount),unsigned(config.count-enabledCount),
              config.automaticRequests?"positive bitmap evidence only":"unknown support retained");note("PID_FILTER_SUMMARY",b);
            obdStatus(discovery.count?"Discovery complete":"Discovery complete: no ECU detected");
            if(!enabledCount&&!watchSnapshot){stopDisplay="No enabled requests";stopRun(stopDisplay);return;}
            runStart=millis();lastSnapshotCheck=runStart;lastContact=runStart;running=true;
            schedule.begin();note("RUN_START","Sequential polling; one transaction at a time; no interval or extra request gap");
          }
        }
      }
      now=millis();
      if(roundDelay.poll(now)){
        // Do not classify the deliberate quiet period as a stale ECU reply.
        // This restarts the liveness grace, not the response timestamp or epoch.
        lastContact=now;probeNeeded=false;
        note("ROUND_RESUME","Round delay elapsed; continuing configured request order");
      }
      if(running||communicationLost){
        if(missedProbes>=2){
          markCommunicationLost("Two connection probes missed; staying in OBD mode");
        }
        if(stopRequested||(running&&automatic::durationReached(config.duration,runStart,now))){
          // Stop scheduling at the duration boundary; let the active exchange finish (up to 10 s).
          if(!diagnostics.busy())stopRun(menuAfterClose?"User confirmed exit to menu":switchRequested?"Mode switch requested":stopRequested?"User requested stop":"Configured duration finished");

        }else if(!diagnostics.busy()&&capturePending()==0&&!communicationRecovery.active()){
          if(communicationLost){
            if(int32_t(now-nextConnectionProbe)>=0){
              nextConnectionProbe=now+1000;
              const uint8_t probe[]={0x01,0x00};connectionProbe=true;probeNeeded=false;++transaction;
              if(!startRequest(probe,sizeof probe))beginCommunicationRecovery("Recovery probe TX failed");
            }
          }else if(discovery.refreshingMaps()){
            uint8_t request[3];size_t length=discovery.request(request);++transaction;
            if(!startRequest(request,length))beginCommunicationRecovery("Freeze-frame support refresh TX failed");
          }else if(probeNeeded&&!roundDelay.paused()){
            const uint8_t probe[]={0x01,0x00};
            connectionProbe=true;probeNeeded=false;++transaction;
            if(!startRequest(probe,sizeof probe))beginCommunicationRecovery("Connection probe TX failed");
          }else if(mode4Requested){
            mode4Requested=false;++transaction;
            const uint8_t request[]={0x04};
            note("MODE04_SEND","Sending clear request from pin 40 button; ECU may accept or reject");

            uint32_t targets[8];size_t targetCount=0;
            if(addressing.rx)targets[targetCount++]=addressing.rx;
            else for(size_t i=0;i<discovery.count;++i)targets[targetCount++]=discovery.ecus[i].id;
            // Keep the existing collection window; inventory is only used to judge confirmation.
            mode4Feedback.begin(targets,targetCount,addressing.rx!=0||!discovery.overflow);
            if(!startRequest(request,sizeof(request))){
              if(mode4Feedback.active){mode4Feedback.finish(millis());note("MODE04_NOT_CONFIRMED","Transmission failed");}
              beginCommunicationRecovery("Manual Mode 04 transmission failed");
            }
          }else if(watchSnapshot&&uint32_t(now-lastSnapshotCheck)>=30000u){
            const uint8_t request[]={2,2,0};lastSnapshotCheck=now;snapshotProbe=true;++transaction;
            note("FREEZE_FRAME_RECHECK","Checking for newly stored frame 00");
            if(!startRequest(request,sizeof request))beginCommunicationRecovery("Freeze-frame recheck TX failed");
          }else if(!roundDelay.paused()){
            int index=schedule.select(config.jobs,config.count);
            if(index>=0){auto &j=config.jobs[index];++transaction;
              char b[110];snprintf(b,sizeof b,"job=%u sequential=1 submitted=%lu",
                unsigned(index+1),(unsigned long)j.sent);
              note("SCHEDULE_SEND",b);
              if(startRequest(j.bytes,j.length)){
                ++j.sent;scheduledRequest=true;scheduledLast=schedule.lastInRound(config.jobs,config.count,size_t(index));
              }
              else beginCommunicationRecovery("Request transmission failed");
            }
          }
        }
      }
      if(running&&uint32_t(now-summaryAt)>=1000){summaryAt=now;summary();}
    }
  }
  if(timeoutTiming.timedOut && roundDelay.paused())timeoutTiming.roundWait=true;
  if(closing&&capturePending()==0&&!finalSummary){
    finalSummary=true;summary();note("CAPTURE_DRAINED","All queued frames processed; final SD flush follows");
  }
  for(unsigned i=0;i<128&&logCount;++i){pumpLog();pumpConsole();}
  pumpConsole();
  MTP.loop();
  if(!canMode()&&!closing&&!finished&&roundDelay.needsSave()&&!diagnostics.busy()&&!logCount){
    writeBatch();flushFiles();flushAt=millis();
    if(fileWriteError()){++sdFailures;sdGood=false;loggingFault=true;}
    if(sdGood&&!loggingFault){
      roundDelay.saved(millis());
      note("ROUND_WAIT","Round output saved; countdown starts now; scheduled requests/probes paused");
    }else stopRun("Round save failed; delay not started");
  }
  if(sdGood&&!diagnostics.busy()&&uint32_t(millis()-flushAt)>=1000){
    writeBatch();flushFiles();flushAt=millis();
    if(fileWriteError()){++sdFailures;sdGood=false;loggingFault=true;}
  }
  if(closing&&finalSummary&&!logCount&&canStopGuard.settled()){
    writeBatch();
    bool ok=automatic::updateClosureSafe(configGood,sdGood,loggingFault,canStopGuard.safe(),
      sdFailures,logDrops,captureDrops,hardwareOverruns,sdBytesUnwritten);
    if(obdfile){
      if(sdGood&&!writeLogFooter(true)){++sdFailures;sdGood=false;loggingFault=true;ok=false;}
      flushFiles();
      if(fileWriteError()){++sdFailures;loggingFault=true;ok=false;}
      closeFiles();
    }
    completedClean=ok;sdGood=false;finished=true;
    queueConsole(ok?"LOG_CLOSED; run complete\n":"RUN_FAILED; check SD/log and reset\n");pumpConsole();
    if(menuAfterClose&&!firmwareUpdateRequested){
      menuAfterClose=false;switchRequested=false;
      if(ok)openModeMenu(); // File closed and CAN halted; SD still belongs to logger.
      else queueConsole("EXIT_FAILED; log did not close cleanly; recording cannot restart\n");
    }else if(switchRequested&&ok&&!firmwareUpdateRequested){
      const bool target=switchToCan;switchRequested=false;
      queueConsole(target?"MODE_SWITCH_START CAN\n":"MODE_SWITCH_START OBD\n");
      startSelectedMode(target); // Old file closed and CAN frozen; no MTP exposure between runs.
    }else {
      switchRequested=false;
      if(sdAccessRequested||firmwareUpdateRequested){sdMode=true;exposeSD();}
    }
  }
}

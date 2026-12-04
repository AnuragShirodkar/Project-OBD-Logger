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
automatic::RequestSpacing requestSpacing;
bool discoveryStarted=false;
uint8_t traceRequestBytes[7]={};size_t traceRequestLength=0;
uint32_t traceRequestAt=0;
bool traceExchangeShown=false;
#if !defined(USB_MTPDISK_SERIAL) || TEENSYDUINO < 160
#error "Select Teensy 1.62.0 and USB Type: Serial + MTP Disk (Experimental)"
#endif
automatic::Config config;
automatic::Schedule schedule;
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
bool namedConfigs=false,obdConfigPresent=false,canConfigPresent=false;
bool switchRequested=false,switchToCan=false;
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
struct LogLine {char text[320];};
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
void obdWrite(const char *text){
  if(logCount==logCapacity){++logDrops;loggingFault=true;return;}
  snprintf(logQueue[logHead].text,sizeof(logQueue[logHead].text),"%s",text);
  logHead=(logHead+1)%logCapacity;++logCount;if(logCount>logPeak)logPeak=logCount;
}
// OBD explanations/payload fragments are complete ASC comment lines, so even
// mid-payload rotation cannot create a fake/uncommented CAN event.
void exchangeWrite(const char *text){
  ascComments.write(text,obdWrite);
}
void obdStatus(const char *text,uint32_t id=0){
  const char *prefix=logTimeReady()?"// ":"// PRE_START power_on_ms ";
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
  const char *prefix=logTimeReady()?"// ":"// PRE_START power_on_ms ";
  when=logMilliseconds(when);
  if(id)snprintf(line,sizeof line,"%s%7lu  %s  %03lX  %s\n",prefix,(unsigned long)when,kind,(unsigned long)id,text?text:"");
  else snprintf(line,sizeof line,"%s%7lu  %s  %s\n",prefix,(unsigned long)when,kind,text?text:"");
  // Keep the readable trace free of periodic scheduler/debug records.
  // Preserve faults, button actions, and final health counters in the sole log.
  if(closing||strstr(kind,"ERROR")||strstr(kind,"FAILED")||strstr(kind,"OVERFLOW")||strstr(kind,"OVERRUN")||!strcmp(kind,"BUS_OFF")||!strncmp(kind,"MODE04_",7)||!strncmp(kind,"PID_FILTER",10))obdWrite(line);
  else queueConsole(line);
}
void note(const char *kind,const char *text){recordAt(millis(),kind,0,text);}
void raw(const char *kind,const obd::Frame &f,uint32_t when){
  const uint64_t captured=captureNowUs();
  if(!strcmp(kind,"TX_SUBMIT"))logTimebase.start(captured,when);
  uint64_t elapsed=0;if(!logElapsed(captured,elapsed))return;
  char line[128];
  if(automatic::formatCanAsc(line,sizeof line,elapsed,
      f.id,f.extended,false,f.len,f.data,true))obdWrite(line);
  else {note("ASC_TX_FORMAT_ERROR","Invalid outgoing CAN frame");loggingFault=true;}
}
bool openLogSegment();
bool writeHeaders();
bool writeCanFooter(){
  if(canFooterWritten)return true;
  const size_t written=obdfile.write((const uint8_t*)automatic::CAN_ASC_END,automatic::CAN_ASC_END_SIZE);
  storageUsed+=written;
  if(written!=automatic::CAN_ASC_END_SIZE){sdBytesUnwritten+=automatic::CAN_ASC_END_SIZE-written;return false;}
  canFooterWritten=true;return true;
}
// Rotate before a batch would cross the cap, including during a long exchange.
// Capture interrupts remain enabled; queued data is written to the new segment.
void prepareLogBatch(size_t pending){
  const size_t reserve=automatic::CAN_ASC_END_SIZE;
  if(!sdGood||!pending||!automatic::needsLogRotation(obdfile.size(),pending+reserve))return;
  if(!writeCanFooter()){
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
    uint32_t start=captureTimer.now();size_t written=file.write((const uint8_t*)buffer,used);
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
  char header[768];
  if(!automatic::formatCanAscHeader(header,sizeof header,FIRMWARE_VERSION,loggerName,obdName,
                                  config.bitrate,configFingerprint,canMode()))return false;
  size_t n=strlen(header),written=obdfile.write((const uint8_t*)header,n);
  storageUsed+=written;if(written!=n)return false;
  if(!canMode()){
    snprintf(header,sizeof header,"// OBD: %u-bit TX %lX RX %lX; configured requests %u\n"
      "// Tx time: mailbox submission; Rx time: software capture; comments use elapsed milliseconds\n"
      "// PRE_START/PRE_REQUEST_RX_POWER_ON comments retain explicitly marked power-on time\n",
      config.address.extended?29:11,(unsigned long)config.address.tx,
      (unsigned long)config.address.rx,unsigned(config.count));
    n=strlen(header);written=obdfile.write((const uint8_t*)header,n);storageUsed+=written;
    if(written!=n)return false;
  }
  return true;
}
void pumpLog(){
  if(!logCount)return;
  const char *line=logQueue[logTail].text;size_t n=strlen(line);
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
void traceExchangeRequest(uint32_t now){
  if(!traceRequestLength)return;
  obd::traceRequest(exchangeWrite,logMilliseconds(now),traceRequestBytes,traceRequestLength);
  obd::tracePayload(exchangeWrite,"TX",addressing.tx,logMilliseconds(traceRequestAt),traceRequestBytes,traceRequestLength);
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
    if(accepted==1){raw(f.data[0]==0x30?"FLOW_TX_SUBMIT":"TX_SUBMIT",f,millis());return true;}
    note("TX_FAILED","No free hardware mailbox");return false;
  }
  void event(const char *kind,uint32_t id,const uint8_t *p,size_t n)override{
    if(n){
      lastContact=millis();missedProbes=0;probeNeeded=false;
      lastObdReplyAt=lastContact;obdReplySeen=true;
    }
    if(!strcmp(kind,"NO_RESPONSE_TIMEOUT")){
      if(connectionProbe)++missedProbes;
      if(uint32_t(millis()-lastContact)>=5000)probeNeeded=true;
    }
    if(!strcmp(kind,"REQUEST_END"))connectionProbe=false;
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
      if(!strcmp(kind,"INVALID_LENGTH")||!strcmp(kind,"INVALID_VALUE"))obdStatus(kind,id);
      if(discovery.busy()){
        bool known=false;for(size_t i=0;i<discovery.count;++i)if(discovery.ecus[i].id==id)known=true;
        if(!known){char line[100];snprintf(line,sizeof line,"%7lu  ECU %u detected, Identifier %03lX\n",(unsigned long)logMilliseconds(millis()),unsigned(discovery.count),(unsigned long)id);exchangeWrite(line);}
      }
      traceExchangeRequest(millis());
      obd::tracePayload(exchangeWrite,"RX",id,logMilliseconds(millis()),p,n);
      exchangeWrite("\n");
    }
    if(discovery.busy()&&n&&(!strcmp(kind,"POSITIVE")||!strcmp(kind,"NEGATIVE")||!strcmp(kind,"RESPONSE_PENDING")))
      if(!discovery.observe(id))recordAt(millis(),"DISCOVERY_OVERFLOW",id,"ECU inventory capacity exceeded");
    if(n==3 && p[0]==0x7F){recordAt(millis(),"NRC",id,nrcName(p[2]));obdStatus(nrcName(p[2]),id);}
    if(!strcmp(kind,"POSITIVE")){
      obd::traceReadiness(exchangeWrite,id,p,n);
      if(discovery.busy()){
        if(discovery.receive(id,p,n))recordAt(millis(),"DISCOVERY_MAP",id,"Validated support bitmap stored");
        else recordAt(millis(),"DISCOVERY_INVALID",id,"Support bitmap not stored; malformed or ECU capacity exceeded");
      }
    }
    // Diagnostic completion never resets the receive controller.
    if(!strcmp(kind,"REQUEST_END")||!strcmp(kind,"CANCELLED"))transactionEnded=true;
  }
} sink;
obd::DiagnosticCore diagnostics(sink);
bool startRequest(const uint8_t *p,size_t n){
  if(canMode()||!configGood)return false;
  uint32_t now=millis();if(!requestSpacing.ready(now))return false;
  uint32_t expected[8];size_t count=discovery.expected(p,n,expected);
  char detail[100];snprintf(detail,sizeof detail,"min_gap_ms=10 initial_timeout_ms=%lu expected_ecus=%u early_completion=%u",(unsigned long)config.responseTimeout,unsigned(count),unsigned(count>0||addressing.rx!=0));
  note("REQUEST_TIMING",detail);
  memcpy(traceRequestBytes,p,n);traceRequestLength=n;traceRequestAt=now;traceExchangeShown=false;
  if(!diagnostics.start(p,n,addressing,now,expected,count))return false;
  requestSpacing.submitted(now);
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
    if(!SD.exists(obdName)){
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
    modeKnown?automatic::modeName(config.mode):"unknown",state,sdMounted,oledReady,
    loggingFault,sdFailures,logDrops,captureDrops,canStarted?FLEXCANb_ESR1(CAN1):0,lastStopReason};
  if(automatic::formatUsbUpdateReply(reply,sizeof reply,snapshot))queueConsole(reply);
  else queueConsole("UPDATE_REPLY_FORMAT_ERROR\n");
}
void startSelectedMode(bool passiveCan);
void pollUserButton(){
  const uint32_t now=millis();
  const unsigned events=userButton.update(digitalRead(MODE4_BUTTON_PIN)==LOW,now);
  if(modeSelection.active){
    const bool confirmed=modeSelection.update(events);
    if(events&automatic::UserButton::ShortPress){
      queueConsole(modeSelection.can?"SELECT_MODE CAN; hold 2 seconds to start\n":"SELECT_MODE OBD; hold 2 seconds to start\n");
    }
    if(confirmed)startSelectedMode(modeSelection.can);
    return; // Consume confirmation here: no Mode 04 or switch on this hold/release.
  }
  if(!configGood||finished||closing||firmwareUpdateRequested)return;
  if(events&automatic::UserButton::ShortPress){
    const bool targetCan=!canMode();
    if(SD.exists(automatic::modeConfigPath(targetCan))){
      switchToCan=targetCan;switchRequested=true;stopRequested=true;
      note("MODE_SWITCH_REQUESTED",targetCan?"Save current log, then load CAN configuration":"Save current log, then load OBD configuration");
    }else note("MODE_SWITCH_UNAVAILABLE","Other mode configuration is missing; current recording continues");
  }
  if(!canMode()&&(events&automatic::UserButton::Pressed))note("MODE04_PRESSED","Hold 2 seconds to clear; short release switches mode");
  if(!canMode()&&(events&automatic::UserButton::LongPress)){
    if(!stopRequested&&!mode4Requested&&!mode4Feedback.occupied()){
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
      if(!overflow&&(!strcmp(command,"stop")||!strcmp(command,"close")))stopRequested=true;
      if(!overflow && (!strcmp(command,"device_info") || !strcmp(command,"update_status")))updateStatus();
      if(!overflow && !strcmp(command,"prepare_update")){
        if(modeSelection.active){modeSelection.active=false;startSelectedMode(modeSelection.can);}
        switchRequested=false;
        firmwareUpdateRequested=true;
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
  firmwareUpdateRequested=false;switchRequested=false;
  mode4Requested=false;mode4Feedback=automatic::Mode4Feedback();
  discovery=automatic::Discovery();schedule=automatic::Schedule();
  requestSpacing=automatic::RequestSpacing();canStopGuard=automatic::CanStopGuard();
  discoveryStarted=connectionProbe=probeNeeded=obdReplySeen=responseSeen=transactionEnded=false;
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
  if(sdMounted&&storageDirectoriesGood)loadConfiguration(path,namedConfigs,passiveCan);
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
  }
  if(storageDirectoriesGood&&obdConfigPresent&&canConfigPresent){
    modeSelection.begin();
    queueConsole("SELECT_MODE OBD; short press selects; hold 2 seconds to start\n");
    return; // Do not allocate/start CAN or open a log before mode selection.
  }
  startSelectedMode(canConfigPresent);
}
void summary(){
  char b[160];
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
    snprintf(b,sizeof b,"job=%u mode=%02X enabled=%u interval_ms=%lu submitted=%lu skipped_periods=%lu late_starts=%lu max_lateness_ms=%lu",
      unsigned(i+1),j.bytes[0],unsigned(j.enabled),(unsigned long)j.interval,(unsigned long)j.sent,(unsigned long)j.skipped,(unsigned long)j.late,(unsigned long)j.maxLate);
    note("SCHEDULE",b);
  }
}
void stopRun(const char *reason){
  if(closing||finished)return;
  lastStopReason=reason;
  if(running&&!canMode()){
    uint32_t end=millis();
    if(automatic::durationReached(config.duration,runStart,end))end=runStart+config.duration-1;
    schedule.finish(config.jobs,config.count,end);
  }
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
    obdReplySeen && uint32_t(now-lastObdReplyAt)<5000;
  const bool lost=!canMode()&&(missedProbes>=2 ||
    (obdReplySeen && !recentReply) || !strcmp(stopDisplay,"ECU disconnected"));
  const bool fault=loggingFault || (closing&&!configGood) ||
    (finished&&!completedClean);
  const bool flowing=recentReply && !closing && !finished && !fault;

  const char *badge=fault?"ERROR":flowing?"LIVE":"WAIT";

  const char *status=running?"RECORDING":"CONNECTING";
  if(!canMode()&&!closing && !finished){
    if(userButton.holdPending()&&!modeSelection.active)status="HOLD CLEAR";
    if(mode4Feedback.phase==automatic::Mode4Feedback::Waiting)status="CLEAR WAIT";
    if(mode4Feedback.phase==automatic::Mode4Feedback::Success)status="CLEAR OK";
    if(mode4Feedback.phase==automatic::Mode4Feedback::Failure)status="CLEAR FAIL";
    if(lost)status="LINK LOST";
  }
  if(canMode()&&!closing&&!finished)status=running?(recentReply?"RECORDING":"NO TRAFFIC"):"STARTING";
  if(closing)status=switchRequested?"SWITCHING":"SAVING";
  if(finished)status=lost?"LINK LOST":fileTransferActive?"SD ACCESS":"STOPPED";
  if(firmwareUpdateRequested&&finished&&completedClean)status="UPDATE READY";
  if(fault)status=sdMounted?"LOG ERROR":"NO SD CARD";
  if(configurationRejected)status="CONFIG ERROR";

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
  if(modeSelection.active){
    drawDisplayBadge(0,25,"SEL");
    drawDisplayBadge(40,28,userButton.holding()?"HOLD":"2s");drawDisplayBadge(85,43,storage);
    // Fixed label positions; only the outline moves with the selected mode.
    // Leave a clear gap below the top badges and keep the frame inside 128x32.
    oled.drawRoundRect(modeSelection.can?73:5,11,50,20,3,SSD1306_WHITE);
    oled.setTextSize(2);oled.setCursor(12,14);oled.print("OBD");
    oled.setCursor(80,14);oled.print("CAN");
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
    drawDisplayBadge(0,25,modeKnown?(canMode()?"CAN":"OBD"):"---");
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
  if(modeSelection.active){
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
        }else if(automatic::formatCanAsc(line,sizeof line,elapsed,f.id,f.extended,
                                   c.frame.flags.remote,f.len,f.data)){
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
  if(configGood&&!closing){
    // error() also reports normal TX/RX state transitions: only flag actual error bits/counters.
    CAN_error_t e;
    for(unsigned i=0;i<8&&can.error(e,false);++i){
      if((e.ESR1&0xFC00u)||e.TX_ERR_COUNTER||e.RX_ERR_COUNTER||((e.ESR1>>4)&3u)){
        char b[100];snprintf(b,sizeof b,"ESR=%08lX ECR=%04X TXerr=%u RXerr=%u",(unsigned long)e.ESR1,e.ECR,e.TX_ERR_COUNTER,e.RX_ERR_COUNTER);
        note("CAN_ERROR",b);
      }
    }
    if(hardwareOverruns){loggingFault=true;}
    if(((FLEXCANb_ESR1(CAN1)>>4)&3u)>=2u){note("BUS_OFF","Automatic run stopped");loggingFault=true;}
    if(loggingFault||!sdGood)stopRun("Logging or CAN failure; reset required");
    else if(canMode()){
      uint32_t now;
      automatic::PassiveAction action;
      // Use a coherent ISR activity snapshot. Commit the idle capture cutoff while
      // masked so a subsequent frame cannot silently restart file-access mode.
      ATOMIC_BLOCK(ATOMIC_RESTORESTATE){
        now=millis();
        action=automatic::passiveAction(running,stopRequested,setupAt,runStart,now,config.startup,config.duration,
                                       canFrameSeen,lastCanFrameAt);
        if(action==automatic::PassiveAction::StopIdle)captureEnabled=false;
      }
      if(action==automatic::PassiveAction::StopUser)stopRun(switchRequested?"Mode switch requested":"User requested stop");
      else if(action==automatic::PassiveAction::Start){
        runStart=now;running=true;captureEnabled=true;
        note("RUN_START","Classical CAN listen-only; no requests, acknowledgements or error frames");
      }else if(action==automatic::PassiveAction::StopDuration){
        stopRun("Configured duration finished");
      }else if(action==automatic::PassiveAction::StopIdle){
        stopRun("No CAN traffic for more than 3 seconds");
      }
      if(running&&uint32_t(now-summaryAt)>=1000){summaryAt=now;summary();}
    }
    else {
      if(stopRequested&&!running&&!diagnostics.busy())stopRun(switchRequested?"Mode switch requested":"User stopped during startup/discovery");
      if(capturePending()==0)diagnostics.tick(millis());
      if(transactionEnded){
        transactionEnded=false;
        if(txPending()){
          // A missing acknowledgement ends communication, not SD integrity.
          // Freeze acknowledgement + complete queue drain/flush still gate ready.
          stopRun("Transmission unconfirmed; stopping CAN and saving log");
          note("TX_UNCONFIRMED","Submitted request has no confirmed completion; not a successful ECU exchange");
        }else if(discovery.busy()&&!closing)discovery.finishTransaction();
      }
      uint32_t now=millis();
      if(!closing&&!running&&!stopRequested&&uint32_t(now-setupAt)>=config.startup){
        if(!discoveryStarted){
          discoveryStarted=true;discovery.begin(false);obdStatus("Connecting...");
          note("DISCOVERY_START","Modes 01/02(frame 00)/06/09; at most two attempts per range; collecting expected-responder maps");
        }
        if(discovery.busy()){
          if(!diagnostics.busy()&&capturePending()==0&&requestSpacing.ready(millis())){
            uint8_t request[3];size_t length=discovery.request(request);++transaction;
            char b[96];snprintf(b,sizeof b,"mode=%02X range=%02X attempt=%u",request[0],request[1],discovery.attemptNumber());
            note("DISCOVERY_SEND",b);
            if(!startRequest(request,length)){loggingFault=true;stopRun("Discovery transmission failed");}
          }
        }else {
          char b[140];snprintf(b,sizeof b,"ECUs=%u overflow=%u; maps used for early completion and conservative PID filtering",unsigned(discovery.count),unsigned(discovery.overflow));note("DISCOVERY_DONE",b);
          if(!discovery.count)note("DISCOVERY_UNKNOWN","No valid support maps; absence is not proof of unsupported data");
          for(size_t e=0;e<discovery.count;++e)for(size_t j=0;j<config.count;++j){
            const auto &job=config.jobs[j];auto support=discovery.support(e,job.bytes[0],job.length>1?job.bytes[1]:0,job.length>2?job.bytes[2]:0);
            snprintf(b,sizeof b,"job=%u mode=%02X identifier=%02X frame=%02X status=%s",unsigned(j+1),job.bytes[0],job.length>1?job.bytes[1]:0,job.length>2?job.bytes[2]:0,automatic::Discovery::name(support));
            recordAt(millis(),"DISCOVERY_SUPPORT",discovery.ecus[e].id,b);
          }
          size_t enabledCount=0;
          for(size_t j=0;j<config.count;++j){
            auto &job=config.jobs[j];auto support=discovery.requestSupport(job.bytes,job.length);
            job.enabled=support!=automatic::Discovery::Unsupported;
            if(job.enabled)++enabledCount;
            snprintf(b,sizeof b,"job=%u mode=%02X identifier=%02X frame=%02X action=%s reason=%s",
              unsigned(j+1),job.bytes[0],job.length>1?job.bytes[1]:0,job.length>2?job.bytes[2]:0,
              job.enabled?"KEEP":"SKIP",support==automatic::Discovery::Unsupported?"ALL_DISCOVERED_ECUS_UNSUPPORTED":automatic::Discovery::name(support));
            note("PID_FILTER",b);
          }
          snprintf(b,sizeof b,"configured=%u enabled=%u skipped=%u; unknown support retained",
            unsigned(config.count),unsigned(enabledCount),unsigned(config.count-enabledCount));note("PID_FILTER_SUMMARY",b);
          obdStatus(discovery.count?"Discovery complete":"Discovery complete: no ECU detected");
          if(!enabledCount){stopDisplay="No enabled requests";stopRun(stopDisplay);return;}
          runStart=millis();lastContact=runStart;running=true;
          schedule.begin(config.jobs,config.count,runStart);note("RUN_START","One transaction at a time; late periods skipped, never replayed");
        }
      }
      now=millis();
      if(running){
        if(missedProbes>=2){
          stopDisplay="ECU disconnected";stopRun(stopDisplay);
        }else if(stopRequested||automatic::durationReached(config.duration,runStart,now)){
          // Stop scheduling at the duration boundary; let the active exchange finish (up to 10 s).
          if(!diagnostics.busy())stopRun(switchRequested?"Mode switch requested":stopRequested?"User requested stop":"Configured duration finished");

        }else if(!diagnostics.busy()&&capturePending()==0&&requestSpacing.ready(millis())){
          if(probeNeeded){
            const uint8_t probe[]={0x01,0x00};
            connectionProbe=true;probeNeeded=false;++transaction;
            if(!startRequest(probe,sizeof probe)){loggingFault=true;stopRun("Connection probe TX failed");}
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
              loggingFault=true;stopRun("Manual Mode 04 transmission failed");
            }
          }else {
            int index=schedule.select(config.jobs,config.count,now);
            if(index>=0){auto &j=config.jobs[index];++transaction;
              char b[110];snprintf(b,sizeof b,"job=%u target_interval_ms=%lu skipped_total=%lu late_starts=%lu",
                unsigned(index+1),(unsigned long)j.interval,(unsigned long)j.skipped,(unsigned long)j.late);
              note("SCHEDULE_SEND",b);
              if(startRequest(j.bytes,j.length))++j.sent;
              else {loggingFault=true;stopRun("Request transmission failed");}
            }
          }
        }
      }
      if(running&&uint32_t(now-summaryAt)>=1000){summaryAt=now;summary();}
    }
  }
  if(closing&&capturePending()==0&&!finalSummary){
    finalSummary=true;summary();note("CAPTURE_DRAINED","All queued frames processed; final SD flush follows");
  }
  for(unsigned i=0;i<128&&logCount;++i){pumpLog();pumpConsole();}
  pumpConsole();
  MTP.loop();
  if(sdGood&&!diagnostics.busy()&&uint32_t(millis()-flushAt)>=1000){
    writeBatch();flushFiles();flushAt=millis();
    if(fileWriteError()){++sdFailures;sdGood=false;loggingFault=true;}
  }
  if(closing&&finalSummary&&!logCount&&canStopGuard.settled()){
    writeBatch();
    bool ok=automatic::updateClosureSafe(configGood,sdGood,loggingFault,canStopGuard.safe(),
      sdFailures,logDrops,captureDrops,hardwareOverruns,sdBytesUnwritten);
    if(obdfile){
      if(sdGood&&!writeCanFooter()){++sdFailures;sdGood=false;loggingFault=true;ok=false;}
      flushFiles();
      if(fileWriteError()){++sdFailures;loggingFault=true;ok=false;}
      closeFiles();
    }
    completedClean=ok;sdGood=false;finished=true;
    queueConsole(ok?"LOG_CLOSED; run complete\n":"RUN_FAILED; check SD/log and reset\n");pumpConsole();
    if(switchRequested&&ok&&!firmwareUpdateRequested){
      const bool target=switchToCan;switchRequested=false;
      queueConsole(target?"MODE_SWITCH_START CAN\n":"MODE_SWITCH_START OBD\n");
      startSelectedMode(target); // Old file closed and CAN frozen; no MTP exposure between runs.
    }else {switchRequested=false;exposeSD();}
  }
}

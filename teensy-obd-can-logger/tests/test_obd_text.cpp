#include <assert.h>
#include <string>
#include <vector>
#include <fstream>
#include "../TeensyOBDSDLogger/ObdTextFormat.h"
#include "../TeensyOBDSDLogger/StoragePaths.h"
#include "../TeensyOBDSDLogger/TraceFormat.h"
std::string output;
std::vector<size_t> reservations;
void writeReserved(const char *s,size_t reservation){
  assert(strlen(s)<320);output+=s;reservations.push_back(reservation);
}
void writeText(const char *s){output+=s;}
struct Existing {
  std::string path;
  bool exists(const char *candidate){return path==candidate;}
};
int main(int argc,char **argv){
  char header[1200],line[160];
  assert(automatic::formatObdTextHeader(header,sizeof header,SKIDRIVE_FIRMWARE_VERSION,
    "SkiDrive_1757338","/OBD_LOG/01_OBD_1757338.LOG",500000,123,false,0x7df,0,false,1,0));
  assert(strstr(header,"Firmware:")&&strstr(header,"SKIDRIVE_T41_PROTO_A"));
  assert(!strstr(header,"DiagRA")&&!strstr(header,"Date:")&&!strstr(header,"Begin Triggerblock"));
  assert(!automatic::formatObdTextHeader(line,8,"x","x","x",500000,0,false,0x7df,0,false,1,0));
  uint8_t tx[8]={2,1,0,0,0,0,0,0},rx[8]={6,0x41,0,0x98,0x3b,0,0x13,0};
  assert(automatic::formatObdCan(line,sizeof line,"TX",false,0x7df,0,false,8,tx));
  assert(!strcmp(line,"TX-CAN:  Std: 7DF   Time:      0   Len:  8   02 01 00 00 00 00 00 00\n"));
  output=header;output+="Example only: simulated frames; not a vehicle test recording.\n\n";output+=line;
  assert(automatic::formatObdCan(line,sizeof line,"RX",false,0x7e8,2,false,8,rx));output+=line;
  obd::traceRequest(writeText,2,tx+1,2);
  std::string expected=output;
  assert(automatic::traceObdPayload(writeReserved,"TX",0x7df,0,tx+1,2));
  assert(reservations.front()==output.size()-expected.size());
  assert(automatic::traceObdPayload(writeReserved,"RX",0x7e8,2,rx+1,6));
  output+='\n';
  assert(automatic::formatObdTextFooter(line,sizeof line,100,true,false));output+=line;
  if(argc>1){std::ofstream file(argv[1],std::ios::binary);assert(file);file<<output;assert(file.good());}
  assert(automatic::formatObdCan(line,sizeof line,"RX",true,0x18daf110,4294967296ull,false,8,rx));
  assert(strstr(line,"Ext: 18DAF110")&&strstr(line,"4294967296"));
  assert(automatic::formatObdCan(line,sizeof line,"RX",false,0x123,0,true,8,NULL));
  assert(strstr(line,"RTR"));
  assert(!automatic::formatObdCan(line,sizeof line,"RX",false,0x800,0,false,8,rx));
  assert(!automatic::formatObdCan(line,sizeof line,"RX",false,0x123,0,false,9,rx));
  assert(!automatic::formatObdCan(line,8,"RX",false,0x123,0,false,8,rx));
  assert(!automatic::formatObdCan(line,sizeof line,"RX",false,0x123,0,false,8,NULL));
  output.clear();reservations.clear();
  uint8_t payload[4095];for(size_t i=0;i<sizeof payload;++i)payload[i]=uint8_t(i);
  assert(automatic::traceObdPayload(writeReserved,"RX",0x7e8,123,payload,sizeof payload));
  assert(output.size()>8192&&reservations.front()==output.size());
  for(size_t i=1;i<reservations.size();++i)assert(!reservations[i]);
  assert(output.find('\n')==output.size()-1); // A complete, single logical line.
  const std::string original=output;
  output.clear();obd::tracePayload(writeText,"RX",0x7e8,123,payload,sizeof payload);
  assert(output==original); // All 4095 bytes, in order; no comment wrappers.
  assert(!automatic::traceObdPayload(writeReserved,"RX",0x7e8,0,payload,4096));
  const size_t n=original.size(),footer=automatic::OBD_TEXT_FOOTER_RESERVE;
  const uint64_t cap=automatic::LogFileLimit;
  assert(!automatic::needsObdGroupRotation(cap-n-footer,0,n));
  assert(automatic::needsObdGroupRotation(cap-n-footer+1,0,n));
  assert(automatic::needsObdGroupRotation(cap-n-footer,1,n));
  // Once preflight succeeds, bounded batch flushes cannot rotate mid-payload.
  uint64_t fileBytes=cap-n-footer;size_t batch=0;
  for(size_t i=0;i<n;++i){++batch;if(batch>=4096){
    assert(!automatic::needsLogRotation(fileBytes,batch+footer));fileBytes+=batch;batch=0;
  }}
  assert(fileBytes+batch+footer==cap);
  assert(automatic::formatObdTextFooter(line,sizeof line,0,false,true));
  assert(strstr(line,"PRE_START power_on_ms")&&strstr(line,"Log segment closed"));
  assert(!strstr(line,"Connection closed"));
  Existing existing;
  const char *path="/OBD_LOG/01_OBD_1757338.LOG";
  for(const char *suffix:{"LOG","ASC","TXT"}){
    existing.path=std::string("/OBD_LOG/01_OBD_1757338.")+suffix;
    assert(automatic::logSequenceUsed(existing,path,false));
  }
  existing.path="/OBD_LOG/02_OBD_1757338.ASC";
  assert(!automatic::logSequenceUsed(existing,path,false));
  existing.path="/CAN_LOG/01_CAN_1757338.TXT";
  assert(!automatic::logSequenceUsed(existing,"/CAN_LOG/01_CAN_1757338.ASC",true));
}

#include "../TeensyOBDSDLogger/CanRecording.h"
#include "../TeensyOBDSDLogger/AscComments.h"
#include "../TeensyOBDSDLogger/TraceFormat.h"
#include <cassert>
#include <cstring>
#include <string>
#include <fstream>
#include <algorithm>
static std::string output;
static automatic::AscComments comments;
void collect(const char *s){assert(strlen(s)<320);output+=s;}
void comment(const char *s){comments.write(s,collect);}
int main(int argc,char **argv){
  char header[768],line[128];
  assert(automatic::formatCanAscHeader(header,sizeof header,"1.2.1-dev17","SkiDrive_1757338",
    "/OBD_LOG/01_OBD_1757338.ASC",500000,0x12345678,false));
  assert(strstr(header,"Operating mode: obd")&&strstr(header,"active OBD request/response"));
  assert(!strstr(header,"listen-only"));
  comments.write("",collect);assert(output.empty());
  comment("first ");comment("fragment\nsecond\n\n");
  assert(output=="// first \n// fragment\n// second\n// \n");
  // Every byte of a maximum-size assembled response remains a comment, even
  // though tracePayload emits it as many separately queued fragments.
  output.clear();uint8_t payload[4095];for(unsigned i=0;i<4095;++i)payload[i]=uint8_t(i);
  obd::tracePayload(comment,"RX",0x7e8,125,payload,sizeof payload);
  assert(output.find("//     125  RX:")==0);
  assert(output.size()>12000&&output.find(" FD FE\n")!=std::string::npos);
  std::string reconstructed;size_t offset=0;
  while(offset<output.size()){
    assert(output.compare(offset,3,"// ")==0);
    size_t end=output.find('\n',offset);assert(end!=std::string::npos);
    reconstructed+=output.substr(offset+3,end-offset-3);offset=end+1;
  }
  // Preserve every byte, while making each fragment independently rotatable.
  std::string expected="    125  RX:  7E8   Len: 4095  ";char hex[4];
  for(unsigned i=0;i<4095;++i){snprintf(hex,sizeof hex," %02X",payload[i]);expected+=hex;}
  assert(reconstructed==expected);
  output.clear();
  const uint8_t tx[]={2,1,12,0,0,0,0,0},rx[]={4,0x41,12,0x1a,0xf8,0,0,0};
  assert(automatic::formatCanAsc(line,sizeof line,1000,0x7df,false,false,8,tx,true));
  assert(strstr(line," Tx   d   8"));output+=line;
  assert(automatic::formatCanAsc(line,sizeof line,2000,0x7e8,false,false,8,rx));output+=line;
  const uint8_t request[]={1,12},response[]={0x41,12,0x1a,0xf8};
  obd::traceRequest(comment,2,request,sizeof request);
  obd::tracePayload(comment,"RX",0x7e8,2,response,sizeof response);
  if(argc>1){std::ofstream f(argv[1]);assert(f);f<<header<<output<<automatic::CAN_ASC_END;assert(f);}
}

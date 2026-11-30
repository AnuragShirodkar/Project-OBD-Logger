#include "../TeensyOBDSDLogger/UsbUpdateProtocol.h"
#include <ArduinoJson.h>
#include <cassert>
#include <cstring>
#include <fstream>
#include <iostream>
int main(int argc,char **argv){
  automatic::UsbUpdateSnapshot s={"SkiDrive_1757338",SKIDRIVE_FIRMWARE_VERSION,"can",
    "not_prepared",true,true,false,0,0,0,0,"none"};
  char reply[768];std::ofstream examples;if(argc>1)examples.open(argv[1],std::ios::binary);
  const char *states[]={"not_prepared","preparing","ready","failed"};
  for(const char *state:states){
    s.state=state;s.loggingFault=!strcmp(state,"failed");
    s.stopReason=!strcmp(state,"not_prepared")?"none":s.loggingFault?
      "Logging or CAN failure; reset required":"Firmware update preparation";
    s.sdFailures=s.loggingFault?1:0;
    assert(automatic::formatUsbUpdateReply(reply,sizeof reply,s));
    assert(!strncmp(reply,"@UPDATE ",8));assert(reply[strlen(reply)-1]=='\n');
    JsonDocument d;assert(!deserializeJson(d,reply+8));
    assert(d.size()==18&&d["protocol"]==1&&d["product"]=="SkiDrive");
    assert(d["hardware"]=="SKIDRIVE_T41_PROTO_A");
    assert(d["state"]==state&&d["id"]==s.id&&d["firmware"]==s.firmware);
    assert(d["logging_fault"]==s.loggingFault&&d["sd_failures"]==s.sdFailures);
    assert(d["flash_enabled"].is<bool>()&&!d["flash_enabled"].as<bool>());
    if(examples)examples<<reply;
  }
  s.stopReason="quote \" slash \\ newline\n tab\t";
  assert(automatic::formatUsbUpdateReply(reply,sizeof reply,s));
  assert(std::strchr(reply,'\n')==reply+strlen(reply)-1);
  JsonDocument escaped;assert(!deserializeJson(escaped,reply+8));assert(escaped["stop_reason"]==s.stopReason);
  char tiny[12];assert(!automatic::formatUsbUpdateReply(tiny,sizeof tiny,s)&&tiny[0]==0);
  char tooLong[300];memset(tooLong,'A',sizeof tooLong-1);tooLong[sizeof tooLong-1]=0;
  s.stopReason=tooLong;assert(!automatic::formatUsbUpdateReply(reply,sizeof reply,s));
  std::cout<<"PASS: USB reply schema fields, hardware revision, all states, escaping and bounded output\n";
}

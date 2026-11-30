#pragma once
#include <stdint.h>
#include <stddef.h>
#include <stdio.h>
#include "ProductIdentity.h"
namespace automatic {
struct UsbUpdateSnapshot {
  const char *id;
  const char *firmware;
  const char *mode;
  const char *state;
  bool sdMounted,oledReady,loggingFault;
  uint32_t sdFailures,logDrops,captureDrops,canEsr1;
  const char *stopReason;
};
// Stop reasons are diagnostic text. Escape them rather than allowing a quote or
// newline in a future reason to corrupt the application's line-delimited JSON.
inline bool escapeUpdateReason(char *out,size_t capacity,const char *input){
  size_t used=0;if(!capacity||!input)return false;
  for(const unsigned char *p=reinterpret_cast<const unsigned char*>(input);*p;++p){
    if(*p=='"'||*p=='\\'){
      if(used+2>=capacity)return false;
      out[used++]='\\';out[used++]=char(*p);
    }else if(*p<0x20){
      if(used+6>=capacity)return false;
      snprintf(out+used,capacity-used,"\\u%04X",unsigned(*p));used+=6;
    }else {if(used+1>=capacity)return false;out[used++]=char(*p);}
  }
  out[used]=0;return true;
}
inline bool formatUsbUpdateReply(char *out,size_t capacity,const UsbUpdateSnapshot &s){
  if(!out||!capacity||!s.id||!s.firmware||!s.mode||!s.state)return false;
  out[0]=0;char reason[256];
  if(!escapeUpdateReason(reason,sizeof reason,s.stopReason))return false;
  const int n=snprintf(out,capacity,
    "@UPDATE {\"protocol\":1,\"product\":\"" SKIDRIVE_PRODUCT "\","
    "\"display_name\":\"" SKIDRIVE_PRODUCT_LABEL "\",\"device_type\":\"OBD_LOGGER\","
    "\"id\":\"%s\",\"firmware\":\"%s\",\"hardware\":\"" SKIDRIVE_HARDWARE_REVISION "\","
    "\"operating_mode\":\"%s\",\"state\":\"%s\",\"sd_mounted\":%s,\"oled_ready\":%s,"
    "\"logging_fault\":%s,\"sd_failures\":%lu,\"log_drops\":%lu,\"capture_drops\":%lu,"
    "\"can_esr1\":%lu,\"stop_reason\":\"%s\",\"flash_enabled\":false}\n",
    s.id,s.firmware,s.mode,s.state,s.sdMounted?"true":"false",s.oledReady?"true":"false",
    s.loggingFault?"true":"false",(unsigned long)s.sdFailures,(unsigned long)s.logDrops,
    (unsigned long)s.captureDrops,(unsigned long)s.canEsr1,reason);
  if(n<0||size_t(n)>=capacity){out[0]=0;return false;}return true;
}
}

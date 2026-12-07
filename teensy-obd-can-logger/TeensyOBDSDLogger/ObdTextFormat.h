#pragma once
#include <stdint.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include "ProductIdentity.h"
#include "LogRotation.h"
namespace automatic {
constexpr size_t OBD_TEXT_FOOTER_RESERVE=80;
inline const char *decimalMilliseconds(char (&storage)[21],uint64_t ms){
  char *p=storage+20;*p=0;
  do{*--p=char('0'+ms%10);ms/=10;}while(ms);
  return p;
}
inline bool formatObdTextHeader(char *out,size_t capacity,const char *firmware,const char *logger,
                                const char *file,uint32_t bitrate,uint32_t fingerprint,
                                bool extended,uint32_t tx,uint32_t rx,bool automaticRequests,
                                size_t entries,uint32_t roundDelay,bool dual=false){
  char txText[32];snprintf(txText,sizeof txText,"%lX",(unsigned long)tx);
  const int n=snprintf(out,capacity,
    SKIDRIVE_PRODUCT_LABEL "\nFirmware:         %s\nDevice ID:        %s\n"
    "Hardware:         " SKIDRIVE_HARDWARE_REVISION "\nFile:             %s\n"
    "Log format:       OBD request/response text\nProtocol:         OBD over CAN (ISO-TP)\n"
    "Bitrate:          %lu bit/s\nAddress bits:     %s\nTransmit ID:      %s\nReceive ID:       %lX\n"
    "Config FNV1a:     %08lX\nRequest selection:%s; entries %u; round delay %lu seconds\n"
    "Automatic entries are finalized after discovery; see AUTO_POLL_READY.\n"
    "Time: elapsed milliseconds from first submitted OBD request.\n"
    "PRE_START / PRE_REQUEST_RX_POWER_ON explicitly mark earlier power-on time.\n"
    "TX-CAN time means mailbox submission; RX-CAN time means software capture.\n"
    "TX/RX blocks contain request bytes and fully assembled response bytes.\n\n",
    firmware,logger,file,(unsigned long)bitrate,dual?"11 and 29":extended?"29":"11",dual?"7DF / 18DB33F1":txText,(unsigned long)rx,
    (unsigned long)fingerprint,automaticRequests?"automatic":"configured",unsigned(entries),(unsigned long)roundDelay);
  return n>=0&&size_t(n)<capacity;
}
inline bool formatObdCan(char *out,size_t capacity,const char *direction,bool extended,
                         uint32_t id,uint64_t ms,bool remote,uint8_t dlc,const uint8_t *data){
  if(dlc>8||id>(extended?0x1FFFFFFFu:0x7FFu)||(!remote&&dlc&&!data))return false;
  char decimal[21];
  int n=snprintf(out,capacity,"%s-CAN:  %s: %0*lX   Time: %6s   Len: %2u  ",
    direction,extended?"Ext":"Std",extended?8:3,(unsigned long)id,decimalMilliseconds(decimal,ms),unsigned(dlc));
  if(n<0||size_t(n)>=capacity)return false;
  size_t used=size_t(n);
  if(remote){
    n=snprintf(out+used,capacity-used," RTR");
    if(n<0||size_t(n)>=capacity-used)return false;
    used+=size_t(n);
  }else for(unsigned i=0;i<dlc;++i){
    n=snprintf(out+used,capacity-used," %02X",data[i]);
    if(n<0||size_t(n)>=capacity-used)return false;
    used+=size_t(n);
  }
  if(used+2>capacity)return false;
  out[used]='\n';out[used+1]=0;return true;
}
using ReservedTextWriter=void (*)(const char *,size_t);
// One logical line, emitted as bounded queue chunks. Its first chunk reserves
// the entire line before rotation, including a maximum 4095-byte payload.
inline bool traceObdPayload(ReservedTextWriter write,const char *direction,uint32_t id,
                            uint64_t ms,const uint8_t *data,size_t length){
  if(!write||length>4095||(length&&!data))return false;
  char text[128],decimal[21];
  const int header=snprintf(text,sizeof text,"%7s  %s:  %03lX   Len: %3u  ",
    decimalMilliseconds(decimal,ms),direction,(unsigned long)id,unsigned(length));
  if(header<0||size_t(header)>=sizeof text)return false;
  write(text,size_t(header)+length*3+1);
  for(size_t offset=0;offset<length;offset+=32){
    int used=0;
    for(size_t i=offset;i<length&&i<offset+32;++i)
      used+=snprintf(text+used,sizeof(text)-used," %02X",data[i]);
    write(text,0);
  }
  write("\n",0);return true;
}
inline bool needsObdGroupRotation(uint64_t fileBytes,size_t batchBytes,size_t logicalBytes){
  return needsLogRotation(fileBytes,uint64_t(batchBytes)+logicalBytes+OBD_TEXT_FOOTER_RESERVE);
}
inline bool formatObdTextFooter(char *out,size_t capacity,uint64_t ms,bool finalClosure,bool preStart){
  char decimal[21];
  const int n=snprintf(out,capacity,"%s%7s  %s\n",preStart?"PRE_START power_on_ms ":"",
    decimalMilliseconds(decimal,ms),finalClosure?"Connection closed":"Log segment closed");
  return n>=0&&size_t(n)<capacity&&size_t(n)<=OBD_TEXT_FOOTER_RESERVE;
}
}

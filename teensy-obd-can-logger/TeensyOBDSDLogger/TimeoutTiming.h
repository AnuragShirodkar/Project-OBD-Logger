#pragma once
#include <stdint.h>

namespace automatic {
// Main-loop measurements for a request that receives no matching response.
struct TimeoutTiming {
  bool tracking=false, timedOut=false, roundWait=false;
  uint32_t start=0, window=0, handled=0, queuedPeak=0, blockedChecks=0, writeMs=0;
  uint8_t request[7]={}, length=0;

  void begin(uint32_t at,uint32_t wait,const uint8_t *bytes,uint8_t size) {
    *this=TimeoutTiming();
    tracking=true;start=at;window=wait;length=size;
    for(uint8_t i=0;i<size;++i)request[i]=bytes[i];
  }
  uint32_t lateMs(uint32_t at) const {
    const uint32_t elapsed=at-start;
    return elapsed>window ? elapsed-window : 0;
  }
  void observeQueue(uint32_t at,uint32_t count,bool blocked) {
    if(!tracking || at-start<window)return;
    if(count>queuedPeak)queuedPeak=count;
    if(blocked && !timedOut && count)++blockedChecks;
  }
  void observeWrite(uint32_t from,uint32_t to) {
    if(tracking)writeMs+=lateMs(to)-lateMs(from);
  }
  bool report(uint32_t at) const {return timedOut && lateMs(at)>=2;}
};
}

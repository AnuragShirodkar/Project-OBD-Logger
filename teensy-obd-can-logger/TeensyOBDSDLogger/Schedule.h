#pragma once
#include <stdint.h>
#include <stddef.h>
namespace automatic {
struct Job {
  bool enabled=true;
  uint8_t addressMask=1; // Combined OBD: bit 0 = 11-bit, bit 1 = 29-bit.
  uint8_t bytes[3]={}; size_t length=0;
  uint32_t sent=0;
};
class Schedule {
  size_t cursor=0;
public:
  void begin(){cursor=0;}
  bool lastInRound(const Job *jobs,size_t count,size_t selected)const{
    if(selected>=count)return false;
    for(size_t i=selected+1;i<count;++i)if(jobs[i].enabled)return false;
    return true;
  }
  // The transaction engine, not a per-PID timer, gates the next opportunity.
  int select(Job *jobs,size_t count) {
    for(size_t n=0;n<count;++n){
      size_t i=(cursor+n)%count; Job &j=jobs[i];
      if(!j.enabled)continue;
      cursor=(i+1)%count;return int(i);
    }
    return -1;
  }
};
}

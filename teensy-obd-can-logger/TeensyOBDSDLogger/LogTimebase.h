#pragma once
#include <stdint.h>
namespace automatic {
// Caller masks interrupts when reading/resetting a clock shared with CAN ISR.
// Anchor once per recording; rotation and communication recovery keep it.
class LogTimebase {
  volatile bool anchored=false;
  volatile uint64_t originUs=0;
  volatile uint32_t originMs=0;
public:
  void reset(){anchored=false;originUs=0;originMs=0;}
  void start(uint64_t us,uint32_t ms){
    if(!anchored){originUs=us;originMs=ms;anchored=true;}
  }
  bool ready()const{return anchored;}
  bool elapsed(uint64_t us,uint64_t &result)const{
    if(!anchored||us<originUs)return false;
    result=us-originUs;return true;
  }
  uint32_t milliseconds(uint32_t ms)const{
    if(!anchored)return ms; // Explicitly labelled PRE_START comments.
    return int32_t(ms-originMs)<0?0:uint32_t(ms-originMs);
  }
};
}

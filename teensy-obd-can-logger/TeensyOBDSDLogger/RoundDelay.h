#pragma once
#include <stdint.h>
namespace automatic {
// The delay starts after the completed round has been written/flushed, not at
// its first request. No blocking sleep: USB, capture and the button keep running.
class RoundDelay {
  bool saving=false,waiting=false;
  uint32_t delayMs=0,savedAt=0;
public:
  void reset(){saving=waiting=false;delayMs=savedAt=0;}
  void complete(uint32_t seconds){
    delayMs=seconds*1000u;saving=delayMs!=0;waiting=false;
  }
  bool needsSave()const{return saving;}
  bool paused()const{return saving||waiting;}
  void saved(uint32_t now){if(saving){saving=false;waiting=true;savedAt=now;}}
  bool poll(uint32_t now){
    if(waiting&&uint32_t(now-savedAt)>=delayMs){waiting=false;return true;}
    return false;
  }
  uint32_t remainingSeconds(uint32_t now)const{
    if(!waiting)return 0;
    const uint32_t elapsed=now-savedAt;
    return elapsed>=delayMs?0:(delayMs-elapsed+999u)/1000u;
  }
};
}

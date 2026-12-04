#pragma once
#include <stdint.h>
namespace automatic {
inline bool durationReached(uint32_t duration,uint32_t started,uint32_t now){return duration!=0&&uint32_t(now-started)>=duration;}
class RequestSpacing {
  uint32_t last=0;bool sent=false;
public:
  bool ready(uint32_t now)const{return !sent||uint32_t(now-last)>=10;}
  void submitted(uint32_t now){last=now;sent=true;}
};
}

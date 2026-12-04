#pragma once
#include <stdint.h>
namespace automatic {
// Debounced short-on-release / long-on-hold events. A boot-held button must
// first be released. Long holds never generate a short press on release.
class UserButton {
  bool initialized=false,candidate=false,stable=true,armed=false,fired=false;
  uint32_t changedAt=0,pressedAt=0;
public:
  enum { Pressed=1, Released=2, LongPress=4, ShortPress=8 };
  unsigned update(bool rawPressed,uint32_t now){
    if(!initialized){initialized=true;candidate=rawPressed;changedAt=now;}
    if(rawPressed!=candidate){candidate=rawPressed;changedAt=now;}
    unsigned events=0;
    if(candidate!=stable&&uint32_t(now-changedAt)>=30){
      stable=candidate;
      if(!stable){
        if(armed&&!fired&&uint32_t(now-pressedAt)<2000)events|=ShortPress;
        armed=true;fired=false;events|=Released;
      }else if(armed){pressedAt=now;events|=Pressed;}
    }
    if(stable&&armed&&!fired&&uint32_t(now-pressedAt)>=2000){fired=true;events|=LongPress;}
    return events;
  }
  bool holding()const{return stable&&armed;}
};
class ModeSelection {
  uint32_t changedAt=0;
public:
  bool active=false,can=false;
  void begin(uint32_t now){active=true;can=false;changedAt=now;}
  void tap(uint32_t now){can=!can;changedAt=now;}
  void hold(uint32_t now){changedAt=now;}
  bool due(uint32_t now)const{return active&&uint32_t(now-changedAt)>=5000;}
  unsigned seconds(uint32_t now)const{
    const uint32_t elapsed=uint32_t(now-changedAt);
    return elapsed>=5000?0:unsigned((5000-elapsed+999)/1000);
  }
};
}

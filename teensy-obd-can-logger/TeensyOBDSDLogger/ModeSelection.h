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
  bool holdPending()const{return holding()&&!fired;}
};
class ModeSelection {
public:
  bool active=false,can=false;
  void begin(){active=true;can=false;}
  // Only an explicit long-press event confirms. Elapsed idle time cannot start.
  bool update(unsigned events){
    if(!active)return false;
    if(events&UserButton::ShortPress)can=!can;
    if(events&UserButton::LongPress){active=false;return true;}
    return false;
  }
};
}

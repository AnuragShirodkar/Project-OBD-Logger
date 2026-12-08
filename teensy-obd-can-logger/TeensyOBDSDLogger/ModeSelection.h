#pragma once
#include <stdint.h>
#include <stddef.h>
namespace automatic {
// Debounced short-on-release / long-on-hold events. A boot-held button must
// first be released. Long holds never generate a short press on release.
class UserButton {
  bool initialized=false,candidate=false,stable=true,armed=false,fired=false;
  uint32_t changedAt=0,pressedAt=0,holdMs=2000;
public:
  enum { Pressed=1, Released=2, LongPress=4, ShortPress=8 };
  unsigned update(bool rawPressed,uint32_t now,bool selecting=false){
    if(!initialized){initialized=true;candidate=rawPressed;changedAt=now;}
    if(rawPressed!=candidate){candidate=rawPressed;changedAt=now;}
    unsigned events=0;
    if(candidate!=stable&&uint32_t(now-changedAt)>=30){
      stable=candidate;
      if(!stable){
        if(armed&&!fired&&uint32_t(now-pressedAt)<holdMs)events|=ShortPress;
        armed=true;fired=false;events|=Released;
      }else if(armed){pressedAt=now;holdMs=selecting?1000:2000;events|=Pressed;}
    }
    if(stable&&armed&&!fired&&uint32_t(now-pressedAt)>=holdMs){fired=true;events|=LongPress;}
    return events;
  }
  bool holding()const{return stable&&armed;}
  bool holdPending()const{return holding()&&!fired;}
};
enum class MenuMode { Sd=0, Can=1, Obd=2 };
inline const char *menuModeName(MenuMode mode){return mode==MenuMode::Sd?"SD":mode==MenuMode::Can?"CAN":"OBD";}
class ModeSelection {
  bool canAvailable=true,obdAvailable=true;
public:
  bool active=false;
  MenuMode choice=MenuMode::Sd;
  void begin(bool allowCan=true,bool allowObd=true){active=true;choice=MenuMode::Sd;canAvailable=allowCan;obdAvailable=allowObd;}
  bool available(MenuMode mode)const{return mode==MenuMode::Sd||(mode==MenuMode::Can?canAvailable:obdAvailable);}
  // Only an explicit long-press event confirms. Elapsed idle time cannot start.
  bool update(unsigned events){
    if(!active)return false;
    if(events&UserButton::ShortPress){
      do{choice=MenuMode((unsigned(choice)+1)%3);}while(!available(choice));
    }
    if(events&UserButton::LongPress){active=false;return true;}
    return false;
  }
};
inline bool idleMediaSafe(bool canStarted,bool fileOpen,uint32_t frames,unsigned textLines,size_t batchBytes){
  return !canStarted&&!fileOpen&&!frames&&!textLines&&!batchBytes;
}
}

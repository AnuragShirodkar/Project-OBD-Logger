#pragma once
#include "ModeSelection.h"
namespace automatic {
// An overlay only: it never owns capture, the schedule, SD or mode selection.
// Only ConfirmExit permits the caller to begin safe recording closure.
class ExitConfirmation {
  uint32_t lastInput=0;
public:
  enum Result { None, Cancel, Timeout, ConfirmExit };
  bool active=false,yes=false;
  void begin(uint32_t now){active=true;yes=false;lastInput=now;}
  void dismiss(){active=false;yes=false;}
  uint32_t remainingSeconds(uint32_t now)const{
    const uint32_t elapsed=now-lastInput;
    return !active||elapsed>=10000?0:(10000-elapsed+999)/1000;
  }
  Result update(unsigned events,bool holding,uint32_t now){
    if(!active)return None;
    if(events)lastInput=now;
    if(events&UserButton::ShortPress)yes=!yes;
    if(events&UserButton::LongPress){
      const Result result=yes?ConfirmExit:Cancel;dismiss();return result;
    }
    if(!holding&&uint32_t(now-lastInput)>=10000){dismiss();return Timeout;}
    return None;
  }
};
}

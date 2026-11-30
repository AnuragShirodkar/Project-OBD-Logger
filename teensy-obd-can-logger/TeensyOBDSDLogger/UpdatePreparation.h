#pragma once
#include <stdint.h>
namespace automatic {
// Request hardware freeze separately, then poll this guard without blocking USB.
// A failed stop is terminal until reset; repeated prepare commands cannot clear it.
class CanStopGuard {
  enum State { Idle, Waiting, Stopped, Failed } state=Idle;
  uint32_t started=0;
public:
  void begin(bool controllerStarted,uint32_t now){
    if(state!=Idle)return;
    started=now;state=controllerStarted?Waiting:Stopped;
  }
  void poll(bool freezeAcknowledged,uint32_t now){
    if(state!=Waiting)return;
    if(freezeAcknowledged)state=Stopped;
    else if(uint32_t(now-started)>=250)state=Failed;
  }
  bool waiting()const{return state==Waiting;}
  bool safe()const{return state==Stopped;}
  bool failed()const{return state==Failed;}
  bool settled()const{return safe()||failed();}
};
inline bool updateClosureSafe(bool configGood,bool sdGood,bool loggingFault,bool canStopped,
                              uint32_t sdFailures,uint32_t logDrops,uint32_t captureDrops,
                              uint32_t overruns,uint32_t unwritten){
  return configGood&&sdGood&&!loggingFault&&canStopped&&!sdFailures&&!logDrops&&
    !captureDrops&&!overruns&&!unwritten;
}
}

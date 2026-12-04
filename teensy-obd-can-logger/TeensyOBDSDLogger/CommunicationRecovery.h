#pragma once
#include "UpdatePreparation.h"
namespace automatic {
// Recovery does not own SD or clear capture-loss counters. Restart a frozen
// controller only after already captured software records have drained.
class CommunicationRecovery {
  CanStopGuard guard;
  bool recovering=false;
public:
  void begin(bool started,uint32_t now){if(!recovering){guard=CanStopGuard();guard.begin(started,now);recovering=true;}}
  void poll(bool ack,uint32_t now){if(recovering)guard.poll(ack,now);}
  bool active()const{return recovering;}
  bool failed()const{return recovering&&guard.failed();}
  bool canRestart(bool queuesEmpty)const{return recovering&&guard.safe()&&queuesEmpty;}
  void resumed(){recovering=false;guard=CanStopGuard();}
};
}

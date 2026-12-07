#pragma once
#include <stdint.h>
namespace automatic {
// Activity age controls the pulse/LIVE badge, not proof of ECU disconnection.
// Some configured services can time out while a connection probe still succeeds.
inline bool obdReplyRecent(bool seen,uint32_t lastReply,uint32_t now){
  return seen&&uint32_t(now-lastReply)<5000;
}
inline bool obdLinkLost(unsigned missedProbes,bool communicationLost,bool recovering){
  return missedProbes>=2||communicationLost||recovering;
}
}

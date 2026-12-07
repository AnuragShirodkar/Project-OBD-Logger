#include "../TeensyOBDSDLogger/ObdLinkStatus.h"
#include <cassert>
#include <cstdio>
int main(){
  using namespace automatic;
  // Replay the observed spare-ECU pattern: measurement requests time out, but
  // the independent 01 00 probe replies about every 5.05 seconds. The pulse
  // can become inactive briefly, without displaying LINK LOST.
  const uint32_t replies[]={274077,279127,284177,289236};
  for(unsigned i=0;i<3;++i){
    assert(obdReplyRecent(true,replies[i],replies[i]+4999));
    assert(!obdReplyRecent(true,replies[i],replies[i]+5000));
    for(uint32_t now=replies[i]+5000;now<replies[i+1];++now){
      assert(!obdReplyRecent(true,replies[i],now));
      assert(!obdLinkLost(0,false,false));
    }
    assert(obdReplyRecent(true,replies[i+1],replies[i+1]));
  }
  assert(!obdReplyRecent(false,0,10000)&&!obdLinkLost(0,false,false));
  assert(!obdLinkLost(1,false,false)); // One unanswered probe is insufficient.
  assert(obdLinkLost(2,false,false)&&obdLinkLost(3,false,false));
  assert(obdLinkLost(0,true,false)&&obdLinkLost(0,false,true));
  assert(!obdLinkLost(0,false,false)); // Valid contact clears the engine's flags.
  assert(obdReplyRecent(true,0xffffff00u,uint32_t(0xffffff00u+4999u)));
  assert(!obdReplyRecent(true,0xffffff00u,uint32_t(0xffffff00u+5000u)));
  puts("PASS: observed 5.05-second successful probe gaps do not imply lost link; genuine probe/recovery loss remains visible");
}

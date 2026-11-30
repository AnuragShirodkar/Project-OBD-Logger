#include <cassert>
#include "../TeensyOBDSDLogger/UpdatePreparation.h"
int main(){
  automatic::CanStopGuard absent;absent.begin(false,0);
  assert(absent.safe()&&absent.settled());
  automatic::CanStopGuard stop;stop.begin(true,100);
  assert(stop.waiting()&&!stop.safe()&&!stop.settled());
  stop.poll(false,349);assert(stop.waiting());
  stop.poll(true,350);assert(stop.safe());
  stop.begin(true,500);assert(stop.safe()); // Repeated preparation is idempotent.
  automatic::CanStopGuard timeout;timeout.begin(true,100);
  timeout.poll(false,350);assert(timeout.failed()&&!timeout.safe());
  timeout.begin(false,400);timeout.poll(true,400);assert(timeout.failed());
  automatic::CanStopGuard wrap;wrap.begin(true,UINT32_MAX-100);
  wrap.poll(false,148);assert(wrap.waiting());
  wrap.poll(false,149);assert(wrap.failed());
  using automatic::updateClosureSafe;
  // No ECU response is required; proven CAN stop and recording integrity are.
  assert(updateClosureSafe(true,true,false,true,0,0,0,0,0));
  assert(!updateClosureSafe(false,true,false,true,0,0,0,0,0));
  assert(!updateClosureSafe(true,false,false,true,0,0,0,0,0));
  assert(!updateClosureSafe(true,true,true,true,0,0,0,0,0));
  assert(!updateClosureSafe(true,true,false,false,0,0,0,0,0));
  assert(!updateClosureSafe(true,true,false,true,1,0,0,0,0));
  assert(!updateClosureSafe(true,true,false,true,0,1,0,0,0));
  assert(!updateClosureSafe(true,true,false,true,0,0,1,0,0));
  assert(!updateClosureSafe(true,true,false,true,0,0,0,1,0));
  assert(!updateClosureSafe(true,true,false,true,0,0,0,0,1));
}

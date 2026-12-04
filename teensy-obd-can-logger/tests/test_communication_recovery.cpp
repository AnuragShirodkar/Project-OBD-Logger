#include "../TeensyOBDSDLogger/CommunicationRecovery.h"
#include <cassert>
#include <cstdio>
int main(){
  using automatic::CommunicationRecovery;
  CommunicationRecovery r;
  assert(!r.active()&&!r.canRestart(true));
  r.begin(true,100);r.poll(false,349);
  assert(r.active()&&!r.failed()&&!r.canRestart(true));
  r.poll(true,349);
  assert(!r.canRestart(false)&&r.canRestart(true));
  r.resumed();assert(!r.active()&&!r.canRestart(true));
  r.begin(true,1000);r.begin(true,1200);r.poll(false,1250);
  assert(r.failed()&&!r.canRestart(true)); // Repeated begin cannot postpone failure.
  r.poll(true,1251);assert(r.failed()); // Late ACK cannot hide a failed halt.
  CommunicationRecovery idle;idle.begin(false,0);
  assert(idle.canRestart(true)&&!idle.canRestart(false));
  CommunicationRecovery wrap;wrap.begin(true,0xffffff00u);wrap.poll(false,0xffffffF9u);
  assert(!wrap.failed());wrap.poll(false,0xffffffFAu);assert(wrap.failed());
  puts("PASS: communication recovery requires halt acknowledgement and drained queues; timeout is latched");
}

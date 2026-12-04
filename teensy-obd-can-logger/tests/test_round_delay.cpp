#include "../TeensyOBDSDLogger/RoundDelay.h"
#include "../TeensyOBDSDLogger/Schedule.h"
#include <cassert>
#include <cstdio>
int main(){
  using namespace automatic;
  RoundDelay delay;Job jobs[15];Schedule schedule;schedule.begin();
  // Simulated completed transactions, not just submitted requests. All fifteen
  // finish before the save gate; no wait is inserted between individual PIDs.
  for(unsigned i=0;i<15;++i){
    assert(!delay.paused());int index=schedule.select(jobs,15);assert(index==int(i));
    assert(schedule.lastInRound(jobs,15,index)==(i==14));
    if(schedule.lastInRound(jobs,15,index))delay.complete(100);
  }
  assert(delay.paused()&&delay.needsSave());
  assert(!delay.poll(999999)); // SD has not saved; no countdown yet.
  delay.saved(1000000);assert(!delay.needsSave());
  assert(delay.remainingSeconds(1000000)==100);
  assert(delay.remainingSeconds(1000001)==100);
  assert(delay.remainingSeconds(1099999)==1&&!delay.poll(1099999));
  assert(delay.poll(1100000)&&!delay.paused());
  assert(schedule.select(jobs,15)==0); // Next complete round starts from the top.
  jobs[14].enabled=false;assert(schedule.lastInRound(jobs,15,13));
  assert(!schedule.lastInRound(jobs,15,12)&&!schedule.lastInRound(jobs,15,15));
  jobs[0].enabled=false;schedule.begin();assert(schedule.select(jobs,15)==1);
  delay.complete(0);assert(!delay.paused());
  delay.complete(100);delay.saved(0xffffff00u);
  assert(!delay.poll(99743));assert(delay.poll(99744));
  delay.complete(86400);delay.saved(1);assert(delay.remainingSeconds(1)==86400);
  assert(!delay.poll(86400000));assert(delay.poll(86400001));
  delay.complete(100);delay.reset();assert(!delay.paused()&&!delay.poll(100000));
  puts("PASS: 15-PID round, save-before-wait, exact 100-second pause, disabled jobs, continuous default, wrap and cancellation");
}

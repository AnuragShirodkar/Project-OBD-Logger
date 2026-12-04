#include "../TeensyOBDSDLogger/LogTimebase.h"
#include <cassert>
#include <cstdio>
int main(){
  automatic::LogTimebase clock;uint64_t value=999;
  assert(!clock.ready()&&!clock.elapsed(100,value));
  clock.start(9000000,9000);assert(clock.ready());
  assert(clock.elapsed(9000000,value)&&value==0);
  assert(clock.elapsed(9006000,value)&&value==6000);
  assert(!clock.elapsed(8999999,value)); // Never unsigned-underflow pre-request RX.
  clock.start(9900000,9900);assert(clock.elapsed(9006000,value)&&value==6000);
  assert(clock.milliseconds(9015)==15);
  clock.reset();assert(!clock.ready());
  clock.start(0x100000000ull,0xfffffff0u);
  assert(clock.elapsed(0x100000001ull,value)&&value==1);
  assert(clock.milliseconds(5)==21); // Power-on millisecond wrap.
  clock.reset();clock.start(123456789012ull,100);
  assert(clock.elapsed(123456789012ull,value)&&value==0);
  puts("PASS: first-event zero, elapsed precision, pre-origin rejection, rotation/recovery continuity and reset");
}

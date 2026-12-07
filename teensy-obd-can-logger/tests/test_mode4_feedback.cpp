#include "../TeensyOBDSDLogger/Mode4Feedback.h"
#include <assert.h>
#include <stdio.h>
int main(){
  automatic::Mode4Feedback f;uint32_t ids[]={0x7e8,0x7e9};uint8_t ok[]={0x44},pending[]={0x7f,4,0x78},bad[]={0x44,0};
  f.queued();assert(f.occupied()&&f.phase==automatic::Mode4Feedback::Waiting);
  f.begin(ids,2,true);f.observe("POSITIVE",ids[0],ok,1);assert(!f.finish(0));
  assert(f.phase==automatic::Mode4Feedback::Failure);
  f.update(900);assert(!f.occupied());
  f.begin(ids,2,true);f.observe("RESPONSE_PENDING",ids[1],pending,3);
  f.observe("POSITIVE",ids[0],ok,1);f.observe("POSITIVE",ids[0],ok,1);f.observe("POSITIVE",ids[1],ok,1);
  assert(f.finish(100));assert(f.phase==automatic::Mode4Feedback::Success);
  f.update(2099);assert(f.phase==automatic::Mode4Feedback::Success);
  f.update(2100);assert(!f.occupied());
  f.begin(ids,1,true);f.observe("NEGATIVE",ids[1],pending,3);f.observe("POSITIVE",ids[0],ok,1);assert(!f.finish(0));
  f.begin(ids,1,true);f.observe("POSITIVE",ids[0],bad,2);assert(!f.finish(0));
  f.begin(ids,1,true);f.observe("POSITIVE",ids[1],ok,1);assert(!f.finish(0));
  f.begin(ids,1,false);f.observe("POSITIVE",ids[0],ok,1);assert(!f.finish(0));
  f.begin(ids,0,true);f.observe("POSITIVE",ids[0],ok,1);assert(!f.finish(0));
  f.begin(ids,1,true);f.observe("POSITIVE",ids[0],ok,1);f.observe("CANCELLED",0,nullptr,0);assert(!f.finish(0));
  f.begin(ids,1,true);f.observe("POSITIVE",ids[0],ok,1);assert(f.finish(0xffffff00u));
  f.update(uint32_t(0xffffff00u+1999u));assert(f.occupied());
  f.update(uint32_t(0xffffff00u+2000u));assert(!f.occupied());
  puts("Mode 04 feedback tests passed");
}

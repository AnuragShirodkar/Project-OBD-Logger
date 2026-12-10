#include "../TeensyOBDSDLogger/Discovery.h"
#include <cassert>
#include <cstdio>
using automatic::Discovery;
int main(){
  Discovery silent;silent.begin();unsigned silentCount=0;
  while(silent.busy()){silent.finishTransaction();++silentCount;}assert(silentCount==5&&silent.count==0);
  Discovery negative;negative.begin();assert(negative.observe(0x7e8));assert(negative.support(0,1,12)==Discovery::Unknown);
  Discovery d;d.begin();uint8_t request[3];assert(d.request(request)==2&&request[0]==1&&request[1]==0);
  uint8_t a[]={0x41,0,0x80,0x10,0,1}; // PID 01, 0C and next-range support.
  assert(d.receive(0x7e8,a,sizeof a));
  uint8_t b[]={0x41,0,0,0,0,0};assert(d.receive(0x7e9,b,sizeof b));
  assert(d.support(0,1,1)==Discovery::Supported&&d.support(0,1,12)==Discovery::Supported);
  assert(d.support(0,1,2)==Discovery::Unsupported&&d.support(0,1,0x20)==Discovery::Supported);
  assert(d.support(0,1,0x21)==Discovery::Unknown&&d.support(1,1,0x21)==Discovery::Unsupported);
  d.finishTransaction();assert(d.attemptNumber()==1);d.request(request);assert(request[1]==0x20);
  uint32_t mapExpected[8];
  assert(d.expected(request,2,mapExpected,true)==1&&mapExpected[0]==0x7e8);
  uint8_t wrong[]={0x41,0,0,0,0,0};assert(!d.receive(0x7e8,wrong,sizeof wrong));
  d.finishTransaction();assert(d.attemptNumber()==2);d.finishTransaction();d.request(request);assert(request[0]==2&&request[1]==0);
  assert(d.expected(request,3,mapExpected,true)==0); // New service collects new responders.
  assert(d.support(0,1,0x21)==Discovery::Unknown); // No response must not become unsupported.
  uint8_t freeze[]={0x42,0,0,0,0x10,0,0};assert(d.receive(0x7e8,freeze,sizeof freeze));
  assert(d.support(0,2,12)==Discovery::Supported&&d.support(0,2,12,1)==Discovery::Unknown);
  freeze[2]=1;assert(!d.receive(0x7e8,freeze,sizeof freeze));
  assert(d.support(1,2,12)==Discovery::Unknown&&d.support(0,3,0)==Discovery::NotApplicable);
  unsigned steps=0;while(d.busy()){d.finishTransaction();assert(++steps<20);}assert(d.count==2);
  uint32_t expected[8];uint8_t rpm[]={1,12};
  assert(d.expected(rpm,2,expected)==1&&expected[0]==0x7e8);
  uint8_t freezeRequest[]={2,12,0};assert(d.expected(freezeRequest,3,expected)==0);
  uint8_t dtc[]={3};assert(d.expected(dtc,1,expected)==0);
  d.begin();assert(d.expected(rpm,2,expected)==0);for(unsigned i=0;i<8;++i)assert(d.receive(0x18daf100+i,a,sizeof a));
  assert(!d.receive(0x18daf108,a,sizeof a)&&d.overflow&&d.count==8);
  // All ranges terminate without wrapping past E0; verify PID FF bit mapping.
  d.begin();steps=0;while(d.busy()){
    size_t n=d.request(request);uint8_t response[7]={};response[0]=request[0]+0x40;response[1]=request[1];
    if(d.probingSnapshot()){d.finishTransaction();continue;}
    unsigned offset=n==3?3:2;response[offset+3]=request[1]==0xE0?2:3;
    if(request[1]==0xE0){response[offset+3]=3;assert(!d.receive(0x7e8,response,offset+4));response[offset+3]=2;}
    assert(d.receive(0x7e8,response,offset+4));d.finishTransaction();assert(++steps<=64);
  }
  assert(d.support(0,1,0xff)==Discovery::Supported);
  // A missing or malformed response cannot establish absence of frame 00.
  for(unsigned scenario=0;scenario<4;++scenario){
    Discovery scan;scan.begin();scan.finishTransaction(); // Mode 01 -> Mode 02 base.
    const uint8_t base[]={0x42,0,0,0x40,0x10,0,1};
    assert(scan.receive(0x7e8,base,sizeof base)&&scan.receive(0x7e9,base,sizeof base));
    scan.finishTransaction();
    assert(scan.request(request)==3&&request[0]==2&&request[1]==2&&request[2]==0);
    const uint8_t empty[]={0x42,2,0,0,0},saved[]={0x42,2,0,1,0x33};
    assert(scan.receive(0x7e8,empty,5));
    if(scenario==0||scenario==3)assert(scan.receive(0x7e9,empty,5));
    if(scenario==1)assert(scan.receive(0x7e9,saved,5));
    if(scenario==2)assert(!scan.receive(0x7e9,empty,4));
    if(scenario==3)scan.overflow=true;
    scan.finishTransaction();scan.request(request);
    assert(request[0]==(scenario==0?6:2)); // Only unanimous absence skips later Mode 02 ranges.
    while(scan.busy())scan.finishTransaction();
    assert(scan.skipEmptySnapshot(freezeRequest,3)==(scenario==0));
    const uint8_t frame1[]={2,12,1},probe[]={2,2,0};
    assert(!scan.skipEmptySnapshot(frame1,3)&&!scan.skipEmptySnapshot(probe,3));
  }
  // Fallback stops after Mode 01 and retains support from either ECU.
  Discovery live;
  live.begin(true);
  uint8_t first[]={0x41,0,0,0x10,0,0}; // PID 0C.
  uint8_t second[]={0x41,0,0,0x08,0,0}; // PID 0D.
  assert(live.receive(0x7e8,first,sizeof first));
  assert(live.receive(0x7e9,second,sizeof second));
  live.finishTransaction();
  assert(!live.busy());
  uint8_t speed[]={1,13}, unsupported[]={1,14};
  assert(live.requestSupport(rpm,2)==Discovery::Supported);
  assert(live.requestSupport(speed,2)==Discovery::Supported);
  assert(live.requestSupport(unsupported,2)==Discovery::Unsupported);
  puts("PASS: per-ECU discovery, continuation, bounded retries, unknown results, freeze frames and capacity");
}

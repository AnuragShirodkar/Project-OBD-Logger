#include "../TeensyOBDSDLogger/AutomaticRequests.h"
#include "../TeensyOBDSDLogger/RoundDelay.h"
#include <cassert>
#include <cstdio>
using namespace automatic;
static void reply(Discovery &d,uint32_t ecu,const uint8_t *request,uint32_t bits){
  if(request[0]==2&&request[1]==2){
    const uint8_t saved[]={0x42,2,0,1,0x33};assert(d.receive(ecu,saved,sizeof saved));return;
  }
  uint8_t p[7]={};p[0]=request[0]+0x40;p[1]=request[1];
  const unsigned offset=request[0]==2?3:2;
  for(unsigned i=0;i<4;++i)p[offset+i]=uint8_t(bits>>(24-i*8));
  assert(d.receive(ecu,p,offset+4));
}
int main(){
  static Config config;const char *why;JsonDocument json;
  assert(!deserializeJson(json,R"({"version":2,"operating_mode":"obd","round_delay_sec":100,"requests":[]})"));
  assert(parseConfig(json.as<JsonVariantConst>(),config,why));
  assert(config.automaticRequests&&config.count==0&&config.roundDelaySec==100&&config.responseTimeout==70);
  Discovery d;d.begin();size_t used=99;
  assert(buildAutomaticRequests(d,config.jobs,MAX_AUTO_REQUESTS,used)==AutoRequestResult::ScanActive&&used==0);
  uint8_t request[3];unsigned steps=0;
  while(d.busy()){
    d.request(request);
    uint32_t bits=request[0]==1?(request[1]?0x80000000u:0x00100001u):
      request[0]==2?0x00100000u:request[0]==6?0x80000000u:0x40000000u;
    reply(d,0x7e8,request,bits);
    if(request[0]==1&&!request[1])reply(d,0x7e9,request,0x00080000u);
    d.finishTransaction();assert(++steps<64);
  }
  assert(buildAutomaticRequests(d,config.jobs,MAX_AUTO_REQUESTS,config.count)==AutoRequestResult::Ready);
  assert(config.count==6);
  const uint8_t expected[][3]={{1,12,0},{1,13,0},{1,0x21,0},{2,12,0},{6,1,0},{9,2,0}};
  for(size_t i=0;i<config.count;++i){
    const auto &job=config.jobs[i];assert(job.enabled&&job.sent==0);
    assert(!memcmp(job.bytes,expected[i],3));assert(job.length==(job.bytes[0]==2?3u:2u));
  }
  // Duplicate support from several ECUs does not generate duplicate requests.
  d.ecus[1].known[0]=d.ecus[0].known[0];
  memcpy(d.ecus[1].maps[0],d.ecus[0].maps[0],sizeof d.ecus[0].maps[0]);
  assert(buildAutomaticRequests(d,config.jobs,MAX_AUTO_REQUESTS,config.count)==AutoRequestResult::Ready&&config.count==5);
  config.jobs[0].bytes[0]=0xAA;
  assert(buildAutomaticRequests(d,config.jobs,4,config.count)==AutoRequestResult::CapacityExceeded);
  assert(config.count==0&&config.jobs[0].bytes[0]==0xAA); // No partial list or silent truncation.
  d.overflow=true;
  assert(buildAutomaticRequests(d,config.jobs,MAX_AUTO_REQUESTS,config.count)==AutoRequestResult::Ready&&config.count==5);
  // Overflow may leave additional ECUs unknown, but cannot erase known evidence.
  Discovery silent;silent.begin();while(silent.busy())silent.finishTransaction();
  assert(buildAutomaticRequests(silent,config.jobs,MAX_AUTO_REQUESTS,config.count)==AutoRequestResult::NoEvidence&&config.count==0);
  assert(silent.observe(0x7e8)); // An ECU ID without valid maps is still insufficient.
  assert(buildAutomaticRequests(silent,config.jobs,MAX_AUTO_REQUESTS,config.count)==AutoRequestResult::NoEvidence);
  Discovery malformed;malformed.begin(true);
  const uint8_t shortMap[]={0x41,0,0xFF,0xFF,0xFF};
  assert(!malformed.receive(0x7e8,shortMap,sizeof shortMap));
  while(malformed.busy())malformed.finishTransaction();
  assert(buildAutomaticRequests(malformed,config.jobs,MAX_AUTO_REQUESTS,config.count)==AutoRequestResult::NoEvidence);

  // Full advertised namespace: 248 non-map identifiers per service, four services.
  Discovery full;full.begin();steps=0;
  while(full.busy()){
    full.request(request);reply(full,0x7e8,request,request[1]==0xE0?0xFFFFFFFEu:0xFFFFFFFFu);
    full.finishTransaction();assert(++steps<=64);
  }
  assert(buildAutomaticRequests(full,config.jobs,MAX_AUTO_REQUESTS,config.count)==AutoRequestResult::Ready);
  assert(config.count==992&&config.count==MAX_AUTO_REQUESTS);
  for(const auto &job:config.jobs){
    assert(job.bytes[0]==1||job.bytes[0]==2||job.bytes[0]==6||job.bytes[0]==9);
    assert(job.bytes[1]!=0&&(job.bytes[1]&31)!=0); // No support-range queries in repeated rounds.
    assert(job.bytes[0]!=3&&job.bytes[0]!=4&&job.bytes[0]!=7&&job.bytes[0]!=10);
    if(job.bytes[0]==2)assert(job.length==3&&job.bytes[2]==0);
  }
  Schedule schedule;schedule.begin();
  for(unsigned i=0;i<1984;++i){const int index=schedule.select(config.jobs,config.count);
    assert(index==int(i%992));assert(schedule.lastInRound(config.jobs,config.count,index)==(i%992==991));}
  assert(buildAutomaticRequests(full,config.jobs,991,used)==AutoRequestResult::CapacityExceeded&&used==0);
  RoundDelay delay;delay.complete(100);delay.saved(1000);
  assert(!delay.poll(100999)&&delay.poll(101000));
  // New vehicle/recovery scan: no stale entries may survive generation with no evidence.
  assert(buildAutomaticRequests(silent,config.jobs,MAX_AUTO_REQUESTS,config.count)==AutoRequestResult::NoEvidence&&config.count==0);
  JsonDocument extended;assert(!deserializeJson(extended,R"({"version":2,"operating_mode":"obd","address_bits":29})"));
  assert(parseConfig(extended.as<JsonVariantConst>(),config,why)&&config.automaticRequests);
  assert(config.address.extended&&config.address.tx==0x18DB33F1&&config.count==0);
  full.ecus[0].id=0x18DAF110;
  assert(buildAutomaticRequests(full,config.jobs,MAX_AUTO_REQUESTS,config.count)==AutoRequestResult::Ready&&config.count==992);
  Discovery watch;watch.begin();watch.finishTransaction();
  const uint8_t base[]={0x42,0,0,0x40,0x10,0,1},empty[]={0x42,2,0,0,0},saved[]={0x42,2,0,1,0x33};
  assert(watch.receive(0x7e8,base,sizeof base));watch.finishTransaction();
  assert(watch.receive(0x7e8,empty,5));
  while(watch.busy())watch.finishTransaction();
  assert(watch.allSnapshotsEmpty());
  assert(!watch.recordSnapshot(0x7e8,saved,4)&&watch.allSnapshotsEmpty());
  assert(watch.recordSnapshot(0x7e9,saved,5)&&!watch.allSnapshotsEmpty());
  watch.refreshSnapshotMaps();watch.request(request);assert(request[0]==2&&request[1]==0);
  assert(watch.receive(0x7e9,base,sizeof base));watch.finishTransaction();
  watch.request(request);assert(request[1]==0x20);
  reply(watch,0x7e9,request,0x80000000);watch.finishTransaction();watch.finishTransaction();
  assert(!watch.busy());
  config.count=1;config.jobs[0]=Job();auto &rpm=config.jobs[0];rpm.length=3;rpm.bytes[0]=2;rpm.bytes[1]=12;
  rpm.enabled=false;rpm.sent=9;config.automaticRequests=false;
  enableSnapshotJobs(watch,config);assert(config.count==1&&rpm.enabled&&rpm.sent==9);
  config.automaticRequests=true;enableSnapshotJobs(watch,config);
  assert(config.count==3&&rpm.sent==9&&config.jobs[2].bytes[1]==0x21);
  enableSnapshotJobs(watch,config);assert(config.count==3);
  puts("PASS: empty/missing config selection, four-service positive-map union, no guessed jobs, deduplication, frame 00, 992-entry full capacity and no partial generation");
}

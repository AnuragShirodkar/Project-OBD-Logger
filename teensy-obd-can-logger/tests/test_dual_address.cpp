#include <assert.h>
#include <string>
#include <vector>
#include "../TeensyOBDSDLogger/DualAddress.h"
#include "../TeensyOBDSDLogger/AutomaticRequests.h"
#include "../TeensyOBDSDLogger/ObdTextFormat.h"
struct Sink:obd::Sink{
  std::vector<obd::Frame> tx;
  bool send(const obd::Frame &f)override{tx.push_back(f);return true;}
  void event(const char*,uint32_t,const uint8_t*,size_t)override{}
};
obd::Frame response(uint32_t id,bool ext){
  obd::Frame f={};f.id=id;f.extended=ext;f.len=8;
  f.data[0]=4;f.data[1]=0x41;f.data[2]=0x0C;return f;
}
void add(automatic::Discovery &d,uint32_t id,uint32_t bits){
  assert(d.observe(id));d.ecus[d.count-1].known[0]=1;d.ecus[d.count-1].maps[0][0]=bits;
}
int main(){
  using namespace automatic;
  JsonDocument json;Config config;const char *error;
  assert(!deserializeJson(json,R"({"version":2,"operating_mode":"obd","address_bits":"both","requests":[]})"));
  assert(parseConfig(json.as<JsonVariantConst>(),config,error)&&config.dualAddress);
  json["tx_id"]="7DF";assert(!parseConfig(json.as<JsonVariantConst>(),config,error));json.remove("tx_id");
  json["rx_id"]="7E8";assert(!parseConfig(json.as<JsonVariantConst>(),config,error));
  json["rx_id"]="0";assert(parseConfig(json.as<JsonVariantConst>(),config,error));
  json["address_bits"]=29;json["tx_id"]="18DB33F1";
  assert(parseConfig(json.as<JsonVariantConst>(),config,error)&&!config.dualAddress&&config.address.extended);
  const uint32_t rpmBit=1u<<20,tempBit=1u<<27,speedBit=1u<<19;
  Discovery eleven,twentynine;add(eleven,0x7e8,rpmBit|tempBit);add(twentynine,0x18daf110,rpmBit|speedBit);
  assert(twentynine.mergeCompleted(eleven)&&twentynine.count==2);
  Job jobs[8];size_t count;
  assert(buildAutomaticRequests(twentynine,jobs,8,count)==AutoRequestResult::Ready&&count==3);
  for(size_t i=0;i<count;++i){jobs[i].addressMask=requestAddressMask(twentynine,jobs[i],true);
    assert(jobs[i].addressMask==(jobs[i].bytes[1]==5?1:jobs[i].bytes[1]==12?3:2));}
  DualSchedule schedule;schedule.begin();
  const int indices[]={0,1,1,2};const bool extended[]={false,false,true,true};
  for(unsigned round=0;round<2;++round)for(unsigned i=0;i<4;++i){
    auto selected=schedule.select(jobs,count);
    assert(selected.index==indices[i]&&selected.extended==extended[i]&&selected.last==(i==3));
  }
  Job unknown;unknown.length=2;unknown.bytes[0]=1;unknown.bytes[1]=0x40;
  assert(requestAddressMask(twentynine,unknown,false)==0); // Both terminal maps exclude it.
  Discovery silent;assert(requestAddressMask(silent,unknown,false)==3);
  twentynine.overflow=true;
  assert(requestAddressMask(twentynine,jobs[1],true)==3);twentynine.overflow=false;
  uint32_t expected[8];const uint8_t rpm[]={1,12};
  assert(twentynine.expected(rpm,2,expected,true,0)==1&&expected[0]==0x7e8);
  static Sink sink;static obd::DiagnosticCore core(sink);core.setResponseWindow(70);core.setFixedInitialWindow(true);
  assert(core.start(rpm,2,functionalAddress(false),0,expected,1));
  core.receive(response(0x18daf110,true),3);core.tick(3);assert(core.busy());
  core.receive(response(0x7e8,false),6);core.tick(6);assert(!core.busy());
  assert(twentynine.expected(rpm,2,expected,true,1)==1&&expected[0]==0x18daf110);
  assert(core.start(rpm,2,functionalAddress(true),6,expected,1));
  assert(sink.tx.back().extended&&sink.tx.back().id==0x18DB33F1);
  core.receive(response(0x7e8,false),8);core.tick(8);assert(core.busy());
  core.receive(response(0x18daf110,true),15);core.tick(15);assert(!core.busy());
  assert(functionalAddress(true).flowId(0x18daf110)==0x18da10f1);
  const uint8_t vin[]={9,2};const uint32_t extendedEcu=0x18daf110;
  assert(core.start(vin,2,functionalAddress(true),100,&extendedEcu,1));
  obd::Frame first={};first.id=extendedEcu;first.extended=true;first.len=8;
  const uint8_t firstBytes[]={0x10,0x14,0x49,2,1,'1','H','G'};
  memcpy(first.data,firstBytes,8);core.receive(first,106);
  assert(sink.tx.back().extended&&sink.tx.back().id==0x18da10f1&&sink.tx.back().data[0]==0x30);
  core.tick(170);assert(core.busy()); // Assembly is not truncated at the initial deadline.
  const uint8_t secondBytes[]={0x21,'C','M','8','2','6','3','3'};
  memcpy(first.data,secondBytes,8);core.receive(first,175);
  const uint8_t thirdBytes[]={0x22,'A','0','0','4','3','5','2'};
  memcpy(first.data,thirdBytes,8);core.receive(first,190);core.tick(190);assert(!core.busy());
  assert(acceptsBothObd(response(0x7e8,false))&&acceptsBothObd(response(0x18daf110,true)));
  assert(!acceptsBothObd(response(0x123,false))&&!acceptsBothObd(response(0x18da1010,true)));
  Discovery a,b;for(unsigned i=0;i<8;++i){add(a,0x7e8+i,rpmBit);add(b,0x18daf110+i,rpmBit);}
  assert(b.mergeCompleted(a)&&b.count==16);
  assert(b.expected(rpm,2,expected,true,0)==8&&b.expected(rpm,2,expected,true,1)==8);
  assert(b.expected(rpm,2,expected,true)==0);
  Discovery active;active.begin();assert(!b.mergeCompleted(active));
  char header[1200];assert(formatObdTextHeader(header,sizeof header,"test","SkiDrive_1","test.LOG",500000,0,false,0x7df,0,true,3,0,true));
  assert(std::string(header).find("11 and 29")!=std::string::npos&&std::string(header).find("7DF / 18DB33F1")!=std::string::npos);
}

#include <assert.h>
#include <fstream>
#include <string>
#include "../TeensyOBDSDLogger/Config.h"
#include "../TeensyOBDSDLogger/Mode4Feedback.h"
struct Sink:obd::Sink{
  obd::Frame last={};bool positive=false;
  bool send(const obd::Frame &frame)override{last=frame;return true;}
  void event(const char *kind,uint32_t,const uint8_t*,size_t)override{
    if(!strcmp(kind,"POSITIVE"))positive=true;
  }
};
int main(){
  JsonDocument json;automatic::Config config;const char *error;
  assert(!deserializeJson(json,R"({"version":2,"operating_mode":"obd","requests":[]})"));
  for(unsigned bits:{11u,29u}){
    json["address_bits"]=bits;json.remove("tx_id");json["rx_id"]="0";
    assert(automatic::parseConfig(json.as<JsonVariantConst>(),config,error));
    assert(config.address.extended==(bits==29));
    assert(config.address.tx==(bits==11?0x7DFu:0x18DB33F1u));
    const auto address=config.address;
    json["tx_id"]=bits==11?"18DB33F1":"7DF";
    assert(!automatic::parseConfig(json.as<JsonVariantConst>(),config,error));
    json["tx_id"]=bits==11?"7DF":"18DB33F1";
    assert(automatic::parseConfig(json.as<JsonVariantConst>(),config,error));
    static Sink sink;static obd::DiagnosticCore core(sink);
    sink.positive=false;core.setResponseWindow(70);core.setFixedInitialWindow(true);
    const uint8_t clear[]={4};const uint32_t expected=bits==11?0x7e8:0x18daf110;
    assert(core.start(clear,1,address,100,&expected,1));
    assert(sink.last.extended==(bits==29)&&sink.last.id==address.tx&&sink.last.data[1]==4);
    obd::Frame response={};response.extended=bits!=29;
    response.id=bits==11?0x18daf110:0x7e8;response.len=8;response.data[0]=1;response.data[1]=0x44;
    core.receive(response,105);core.tick(105);assert(core.busy()&&!sink.positive);
    response.extended=bits==29;response.id=expected;
    core.receive(response,106);core.tick(106);assert(!core.busy()&&sink.positive);
    automatic::Mode4Feedback feedback;feedback.begin(&expected,1,true);
    const uint8_t accepted[]={0x44};feedback.observe("POSITIVE",expected,accepted,1);
    assert(feedback.finish(106));
    std::ifstream file(bits==11?"config.obd.11bit.example.json":"config.obd.29bit.example.json");assert(file);
    const std::string text((std::istreambuf_iterator<char>(file)),std::istreambuf_iterator<char>());
    JsonDocument example;assert(!deserializeJson(example,text));
    automatic::Config parsed;assert(automatic::parseConfig(example.as<JsonVariantConst>(),parsed,error));
    assert(parsed.address.extended==(bits==29)&&parsed.automaticRequests);
  }
  json.remove("tx_id");json["address_bits"]="both";
  assert(!automatic::parseConfig(json.as<JsonVariantConst>(),config,error));
  json["address_bits"].to<JsonArray>().add(11);
  assert(!automatic::parseConfig(json.as<JsonVariantConst>(),config,error));
  json["address_bits"]=29;json["operating_mode"]="can";
  assert(!automatic::parseConfig(json.as<JsonVariantConst>(),config,error));
}

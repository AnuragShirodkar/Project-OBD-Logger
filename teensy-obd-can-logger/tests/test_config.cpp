#include "../TeensyOBDSDLogger/Config.h"
#include <assert.h>
#include <fstream>
#include <iostream>
bool parse(const char *text){JsonDocument d;assert(!deserializeJson(d,text));automatic::Config c;const char *error;return automatic::parseConfig(d.as<JsonVariantConst>(),c,error);}
int main(){
  for(const char *example:{"config.obd.example.json","config.can.example.json","config.template.json","config.obd.round-delay.example.json","config.obd.auto.example.json"}){
    std::ifstream input(example);assert(input);JsonDocument exampleDocument;
    assert(!deserializeJson(exampleDocument,input));automatic::Config exampleConfig;const char *why;
    assert(automatic::parseConfig(exampleDocument.as<JsonVariantConst>(),exampleConfig,why));
  }
  assert(parse(R"({"version":2,"operating_mode":"can"})"));
  assert(!parse(R"({"version":2,"operating_mode":"can","round_delay_sec":100})"));
  for(const char *badDelay:{"-1","1.5","86401","4294967295","null","true","\"100\""}){
    std::string text=std::string("{\"version\":2,\"operating_mode\":\"obd\",\"round_delay_sec\":")+badDelay+",\"requests\":[{\"request\":\"01 0C\"}]}";
    assert(!parse(text.c_str()));
  }
  {JsonDocument timed;assert(!deserializeJson(timed,R"({"version":2,"operating_mode":"obd","round_delay_sec":100,"requests":[{"request":"01 0C"}]})"));
    automatic::Config round;const char *why;
    assert(automatic::parseConfig(timed.as<JsonVariantConst>(),round,why)&&round.roundDelaySec==100);
    timed["round_delay_sec"]=86400;assert(automatic::parseConfig(timed.as<JsonVariantConst>(),round,why)&&round.roundDelaySec==86400);
    timed.remove("round_delay_sec");assert(automatic::parseConfig(timed.as<JsonVariantConst>(),round,why)&&round.roundDelaySec==0);}
  assert(parse(R"({"version":2,"operating_mode":"can","bitrate":1000000,"startup_delay_ms":100,"run_duration_ms":1000})"));
  assert(parse(R"({"version":2,"operating_mode":"obd","requests":[{"request":"01 0C","interval_ms":250}]})"));
  for(const char *bad:{R"({})",R"({"version":2})",R"({"version":3,"operating_mode":"can"})",
      R"({"version":1,"operating_mode":"can","requests":[{"request":"03","interval_ms":10}]})",
      R"({"version":2,"operating_mode":"CAN"})",R"({"version":2,"operating_mode":null})",
      R"({"version":2,"operating_mode":"can","requests":[]})",
      R"({"version":2,"operating_mode":"can","address_bits":11})",
      R"({"version":2,"operating_mode":"can","tx_id":"123"})",
      R"({"version":2,"operating_mode":"can","rx_id":"123"})",
      R"({"version":2,"operating_mode":"can","response_timeout_ms":70})",
      R"({"version":2,"operating_mode":"can","bitrate":333333})",
      R"({"version":2,"operating_mode":"can","run_duration_ms":1})"})assert(!parse(bad));
  {JsonDocument can;assert(!deserializeJson(can,R"({"version":2,"operating_mode":"can"})"));
    automatic::Config passive;const char *why;
    assert(automatic::parseConfig(can.as<JsonVariantConst>(),passive,why));
    assert(passive.mode==automatic::OperatingMode::Can&&passive.count==0&&passive.startup==0&&passive.duration==0&&passive.bitrate==500000);}
  JsonDocument d;std::ifstream file("config.json");assert(!deserializeJson(d,file));
  automatic::Config c;const char *error;assert(automatic::parseConfig(d.as<JsonVariantConst>(),c,error));
  assert(c.duration==0&&c.bitrate==500000&&c.count==64&&c.responseTimeout==70);
  assert(c.mode==automatic::OperatingMode::Obd);
  bool mode6=false;for(size_t i=0;i<c.count;++i){assert(c.jobs[i].bytes[0]!=4&&c.jobs[i].bytes[0]!=5&&c.jobs[i].bytes[0]!=8);if(c.jobs[i].bytes[0]==6)mode6=true;}assert(mode6);
  assert(parse(R"({"version":1,"requests":[{"request":"06 00","interval_ms":10}]})"));
  assert(!parse(R"({"version":1,"requests":[{"request":"06","interval_ms":10}]})"));
  for(const char *blocked:{"05 00","08 00"}){JsonDocument bad=d;bad["requests"][0]["request"]=blocked;automatic::Config ignored;assert(!automatic::parseConfig(bad.as<JsonVariantConst>(),ignored,error));}
  JsonDocument capacity;capacity["version"]=1;auto entries=capacity["requests"].to<JsonArray>();
  automatic::Config large;
  for(unsigned i=0;i<256;++i){
    char request[8];snprintf(request,sizeof request,"01 %02X",i);
    auto item=entries.add<JsonObject>();item["request"]=request;item["interval_ms"]=10;
    if(i+1==64||i+1==200||i+1==256){
      assert(automatic::parseConfig(capacity.as<JsonVariantConst>(),large,error)&&large.count==i+1);
    }
  }
  std::string encoded;serializeJsonPretty(capacity,encoded);
  assert(encoded.size()>8192&&automatic::configSizeAllowed(encoded.size()));
  JsonDocument reloaded;assert(!deserializeJson(reloaded,encoded,DeserializationOption::NestingLimit(4)));
  assert(automatic::parseConfig(reloaded.as<JsonVariantConst>(),large,error)&&large.count==256);
  automatic::Schedule full;full.begin();
  for(int i=0;i<512;++i)assert(full.select(large.jobs,large.count)==i%256);
  large.jobs[255].enabled=false;full.begin();
  for(int i=0;i<510;++i)assert(full.select(large.jobs,large.count)==i%255);
  assert(automatic::configSizeAllowed(32768));assert(!automatic::configSizeAllowed(32769));
  auto extra=entries.add<JsonObject>();extra["request"]="09 02";extra["interval_ms"]=10;
  assert(!automatic::parseConfig(capacity.as<JsonVariantConst>(),large,error));
  assert(!strcmp(error,"Use 1 to 256 requests"));
  entries.remove(256);capacity["requests"][255]["request"]="01 00";
  assert(!automatic::parseConfig(capacity.as<JsonVariantConst>(),large,error));
  assert(!strcmp(error,"Duplicate request"));
  entries.clear();assert(automatic::parseConfig(capacity.as<JsonVariantConst>(),large,error));
  assert(large.automaticRequests&&large.count==0);
  capacity.remove("requests");assert(automatic::parseConfig(capacity.as<JsonVariantConst>(),large,error));
  assert(large.automaticRequests&&large.count==0);
  for(const char *bad:{"null","true","1","\"auto\"","{}"}){
    std::string text=std::string("{\"version\":2,\"operating_mode\":\"obd\",\"requests\":")+bad+"}";
    assert(!parse(text.c_str()));
  }
  // Keep scheduler timing tests independent of the shipped request list.
  JsonDocument fixture;assert(!deserializeJson(fixture,R"({"version":1,"requests":[{"request":"01 0C","interval_ms":10},{"request":"02 0C 00","interval_ms":10},{"request":"03","interval_ms":10},{"request":"07","interval_ms":10},{"request":"0A","interval_ms":10},{"request":"09 02","interval_ms":1000}]})"));
  assert(automatic::parseConfig(fixture.as<JsonVariantConst>(),c,error));
  assert(!c.automaticRequests);
  assert(parse(R"({"version":1,"requests":[{"request":"03","interval_ms":10}]})"));
  assert(!parse(R"({"version":1,"requests":[{"request":"04","interval_ms":10}]})"));
  assert(!parse(R"({"version":1,"requests":[{"request":"02 0C","interval_ms":10}]})"));
  assert(!parse(R"({"version":1,"requests":[{"request":"03","interval_ms":1}]})"));
  assert(!parse(R"({"version":1,"bitrate":333333,"requests":[{"request":"03","interval_ms":10}]})"));
  assert(!parse(R"({"version":1,"bitrate":-1,"requests":[{"request":"03","interval_ms":10}]})"));
  assert(!parse(R"({"version":1,"bitrte":500000,"requests":[{"request":"03","interval_ms":10}]})"));
  assert(!parse(R"({"version":1,"tx_id":"7DF","rx_id":"7E8","requests":[{"request":"03","interval_ms":10}]})"));
  assert(parse(R"({"version":1,"tx_id":"7E0","rx_id":"7E8","requests":[{"request":"03","interval_ms":10}]})"));
  assert(!parse(R"({"version":1,"requests":[{"request":"03","interval_ms":10},{"request":"03","interval_ms":20}]})"));
  assert(parse(R"({"version":1,"run_duration_ms":0,"requests":[{"request":"03","interval_ms":10}]})"));
  assert(!parse(R"({"version":1,"run_duration_ms":1,"requests":[{"request":"03","interval_ms":10}]})"));
  assert(parse(R"({"version":1,"run_duration_ms":60000,"requests":[{"request":"03","interval_ms":10}]})"));
  automatic::Schedule s;s.begin();
  for(int i=0;i<18;++i)assert(s.select(c.jobs,c.count)==i%6);
  c.jobs[2].enabled=false;s.begin();
  const int enabledOrder[]={0,1,3,4,5};
  for(int i=0;i<15;++i)assert(s.select(c.jobs,c.count)==enabledOrder[i%5]);
  assert(parse(R"({"version":2,"operating_mode":"obd","requests":[{"request":"01 0C"}]})"));
  assert(!parse(R"({"version":2,"operating_mode":"obd","response_timeout_ms":10,"requests":[{"request":"01 0C"}]})"));
  assert(!parse(R"({"version":2,"operating_mode":"obd","response_timeout_ms":10000,"requests":[{"request":"01 0C"}]})"));
  assert(parse(R"({"version":2,"operating_mode":"obd","response_timeout_ms":70,"requests":[{"request":"01 0C"}]})"));
  std::cout<<"Config limits, migration and sequential ordering tests passed\n";
}

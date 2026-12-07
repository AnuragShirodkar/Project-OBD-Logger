#pragma once
#include <ArduinoJson.h>
#include "DiagnosticCore.h"
#include "Schedule.h"
namespace automatic {
enum class OperatingMode { Obd, Can };
inline const char *modeName(OperatingMode mode){return mode==OperatingMode::Can?"can":"obd";}
constexpr unsigned MAX_CONFIG_REQUESTS=256;
// Four one-byte identifier spaces, excluding 00/20/.../E0 support queries.
// Explicit JSON still has its separate 256-entry limit.
constexpr unsigned MAX_AUTO_REQUESTS=4*248;
constexpr size_t MAX_CONFIG_BYTES=32768;
inline bool configSizeAllowed(size_t bytes){return bytes<=MAX_CONFIG_BYTES;}
struct Config {
  OperatingMode mode=OperatingMode::Obd;
  uint32_t bitrate=500000,startup=5000,duration=0,responseTimeout=70,roundDelaySec=0;
  bool automaticRequests=false;
  bool dualAddress=false;
  obd::Address address; Job jobs[MAX_AUTO_REQUESTS];size_t count=0;
};
inline bool hexId(const char *s,uint32_t &id){
  if(!s||!*s)return false;
  id=0;
  for(;*s;++s){unsigned d;
    if(*s>='0'&&*s<='9')d=*s-'0';else if(*s>='A'&&*s<='F')d=*s-'A'+10;
    else if(*s>='a'&&*s<='f')d=*s-'a'+10;else return false;
    if(id>(0x1FFFFFFFu-d)/16)return false;
    id=id*16+d;
  }return true;
}
inline bool readUInt(JsonObjectConst o,const char *key,uint32_t &value,uint32_t lo,uint32_t hi){
  if(o[key].isUnbound())return true;
  if(!o[key].is<uint32_t>())return false;
  value=o[key].as<uint32_t>();return value>=lo&&value<=hi;
}
inline bool parseConfig(JsonVariantConst input,Config &c,const char *&error){
  c=Config(); error="Invalid config.json";
  if(!input.is<JsonObjectConst>())return false;
  JsonObjectConst o=input.as<JsonObjectConst>();
  if(!o["version"].is<unsigned>()||(o["version"].as<unsigned>()!=1&&o["version"].as<unsigned>()!=2)){
    error="version must be 1 or 2";return false;
  }
  const bool modern=o["version"].as<unsigned>()==2;
  if(modern){
    if(!o["operating_mode"].is<const char*>()){error="operating_mode required for version 2";return false;}
    const char *mode=o["operating_mode"];
    if(!strcmp(mode,"can"))c.mode=OperatingMode::Can;
    else if(strcmp(mode,"obd")){error="operating_mode must be obd or can";return false;}
  }
  if(c.mode==OperatingMode::Can)c.startup=0;
  for(JsonPairConst kv:o){const char *k=kv.key().c_str();
    const bool common=!strcmp(k,"version")||!strcmp(k,"bitrate")||!strcmp(k,"startup_delay_ms")||!strcmp(k,"run_duration_ms");
    const bool selector=modern&&!strcmp(k,"operating_mode");
    const bool diagnostic=c.mode==OperatingMode::Obd&&(!strcmp(k,"address_bits")||!strcmp(k,"tx_id")||!strcmp(k,"rx_id")||!strcmp(k,"response_timeout_ms")||!strcmp(k,"requests")||!strcmp(k,"round_delay_sec"));
    if(!common&&!selector&&!diagnostic){error="Unknown or mode-incompatible configuration key";return false;}
  }
  if(!readUInt(o,"bitrate",c.bitrate,125000,1000000)||
     (c.bitrate!=125000&&c.bitrate!=250000&&c.bitrate!=500000&&c.bitrate!=1000000)){error="Unsupported bitrate";return false;}
  if(!readUInt(o,"startup_delay_ms",c.startup,0,600000)||!readUInt(o,"run_duration_ms",c.duration,0,86400000)){
    error="Timing outside allowed range";return false;
  }
  if(c.duration&&c.duration<1000){error="Nonzero run duration must be at least 1000 ms";return false;}
  if(c.mode==OperatingMode::Can){error=nullptr;return true;}
  if(!readUInt(o,"round_delay_sec",c.roundDelaySec,0,86400)){
    error="round_delay_sec must be a whole number from 0 to 86400";return false;
  }
  uint32_t bits=11;
  c.dualAddress=o["address_bits"].is<const char*>()&&!strcmp(o["address_bits"].as<const char*>(),"both");
  if(c.dualAddress){
    if(!modern||!o["tx_id"].isUnbound()||(!o["rx_id"].isUnbound()&&
       (!o["rx_id"].is<const char*>()||strcmp(o["rx_id"].as<const char*>(),"0")))){
      error="Both addressing requires version 2, omitted tx_id and omitted rx_id or string 0";return false;
    }
  }else if(!readUInt(o,"address_bits",bits,11,29)||(bits!=11&&bits!=29)){error="address_bits must be 11, 29 or string both";return false;}
  c.address.extended=bits==29;c.address.tx=bits==29?0x18DB33F1:0x7DF;
  if(!o["tx_id"].isUnbound()&&(!o["tx_id"].is<const char*>()||!hexId(o["tx_id"],c.address.tx)))return false;
  if(!o["rx_id"].isUnbound()&&(!o["rx_id"].is<const char*>()||!hexId(o["rx_id"],c.address.rx)))return false;
  uint32_t limit=bits==29?0x1FFFFFFF:0x7FF, functional=bits==29?0x18DB33F1:0x7DF;
  if(c.address.tx>limit||c.address.rx>limit||(!c.address.rx&&c.address.tx!=functional)||(c.address.rx&&c.address.tx==functional)||c.address.rx==c.address.tx){error="Invalid functional/physical address pair";return false;}
  if(!readUInt(o,"startup_delay_ms",c.startup,0,600000)||!readUInt(o,"run_duration_ms",c.duration,0,86400000)||!readUInt(o,"response_timeout_ms",c.responseTimeout,70,70)){error="Timing outside allowed range; OBD initial response timeout is fixed at 70 ms";return false;}
  if(c.duration&&c.duration<1000){error="Nonzero run duration must be at least 1000 ms";return false;}
  if(o["requests"].isUnbound()){c.automaticRequests=true;error=nullptr;return true;}
  if(!o["requests"].is<JsonArrayConst>()){error="requests must be an array or omitted for automatic polling";return false;}
  JsonArrayConst a=o["requests"].as<JsonArrayConst>();
  if(a.size()>MAX_CONFIG_REQUESTS){error="Use 1 to 256 requests";return false;}
  if(!a.size()){c.automaticRequests=true;error=nullptr;return true;}
  for(JsonVariantConst v:a){
    if(!v.is<JsonObjectConst>())return false;
    JsonObjectConst item=v.as<JsonObjectConst>();
    for(JsonPairConst kv:item)if(strcmp(kv.key().c_str(),"request")&&strcmp(kv.key().c_str(),"interval_ms"))return false;
    Job &j=c.jobs[c.count];
    if(!item["request"].is<const char*>()||!obd::parseHex(item["request"],j.bytes,3,j.length)){error="Invalid request hex bytes";return false;}
    unsigned mode=j.bytes[0];
    if(!((mode==1&&j.length==2)||(mode==2&&j.length==3)||((mode==3||mode==7||mode==10)&&j.length==1)||((mode==6||mode==9)&&j.length==2))){error="Only modes 01,02,03,06,07,09,0A with correct parameters allowed";return false;}
    // Accept a well-formed old interval for migration, but do not schedule by it.
    // New generators omit interval_ms. No hidden per-request wait remains.
    uint32_t legacyInterval=10;
    if(!readUInt(item,"interval_ms",legacyInterval,10,3600000)){error="Legacy interval_ms must be 10..3600000; omit it for sequential polling";return false;}
    for(size_t i=0;i<c.count;++i)if(c.jobs[i].length==j.length&&!memcmp(c.jobs[i].bytes,j.bytes,j.length)){error="Duplicate request";return false;}
    ++c.count;
  }
  error=nullptr;return true;
}
}

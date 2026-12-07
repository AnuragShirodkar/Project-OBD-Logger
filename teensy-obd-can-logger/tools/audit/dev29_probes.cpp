// Read-only host probes of dev29 production headers, not firmware fixes.
// Findings intentionally report current behavior; do not add this executable to
// the normal regression suite as a requirement to preserve defective behavior.
#include <stdio.h>
#include <string.h>
#include <vector>
#include <string>
#include <ArduinoJson.h>
#include "../../TeensyOBDSDLogger/DiagnosticCore.h"
#include "../../TeensyOBDSDLogger/Config.h"
#include "../../TeensyOBDSDLogger/LogTimebase.h"
#include "../../TeensyOBDSDLogger/src/mtp/SdExitGuard.h"
struct Sink:obd::Sink {
  std::vector<std::string> events;
  bool send(const obd::Frame&)override{return true;}
  void event(const char *s,uint32_t,const uint8_t*,size_t)override{events.push_back(s);}
  bool saw(const char *s)const{for(const auto &e:events)if(e==s)return true;return false;}
};
int main(){
  static Sink sink;static obd::DiagnosticCore core(sink);
  core.setResponseWindow(70);core.setFixedInitialWindow(true);
  const uint8_t request[]={9,2};const uint32_t ecu=0x7e8;obd::Address address;
  if(!core.start(request,2,address,0,&ecu,1))return 2;
  obd::Frame f={};f.id=ecu;f.len=8;
  const uint8_t first[]={0x10,0x14,0x49,2,1,'1','H','G'};
  const uint8_t second[]={0x21,'C','M','8','2','6','3','3'};
  const uint8_t third[]={0x22,'A','0','0','4','3','5','2'};
  memcpy(f.data,first,8);core.receive(f,6);
  // Main calls tick only after all capture queues are empty. Model queued
  // traffic deferring that call while actual CAN timestamps advance.
  memcpy(f.data,second,8);core.receive(f,1506);
  memcpy(f.data,third,8);core.receive(f,1516);core.tick(1516);
  printf("{\"probe\":\"late_consecutive_frame\",\"gap_ms\":1500,\"positive_accepted\":%s,\"isotp_timeout_reported\":%s}\n",
    sink.saw("POSITIVE")?"true":"false",sink.saw("ISOTP_TIMEOUT")?"true":"false");
  automatic::LogTimebase time;time.start(0,0);
  printf("{\"probe\":\"elapsed_milliseconds\",\"input_ms\":2147483648,\"result_ms\":%lu}\n",
    (unsigned long)time.milliseconds(0x80000000u));
  JsonDocument document;automatic::Config config;const char *error=nullptr;
  const auto parse=deserializeJson(document,R"({"version":2,"operating_mode":"obd","address_bits":11,"address_bits":29,"requests":[]})");
  bool accepted=!parse&&automatic::parseConfig(document.as<JsonVariantConst>(),config,error);
  printf("{\"probe\":\"duplicate_config_property\",\"accepted\":%s,\"effective_bits\":%u}\n",
    accepted?"true":"false",config.address.extended?29:11);
  obd_mtp::SdExitGuard exit;
  exit.awaitingUpload(true);exit.commandFinished(100);exit.request(200);
  // Current SendObject error branch closes the storage file but does not
  // clear this flag; success or CloseSession are the only clearing routes.
  printf("{\"probe\":\"failed_upload_guard_model\",\"can_exit_after_60s_without_CloseSession\":%s}\n",
    exit.ready(60200,false)?"true":"false");
}

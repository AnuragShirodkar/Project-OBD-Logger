#pragma once
#include <stdint.h>
namespace obd_mtp {
// A quiet period alone is insufficient while SendObjectInfo awaits file data.
class SdExitGuard {
  bool requested=false,uploadPending=false;
  uint32_t requestedAt=0,lastCommand=0;
public:
  void request(uint32_t now){requested=true;requestedAt=now;}
  void cancel(){requested=false;}
  void commandFinished(uint32_t now){lastCommand=now;}
  void awaitingUpload(bool pending){uploadPending=pending;}
  bool ready(uint32_t now,bool queuedPacket)const{
    return requested&&!uploadPending&&!queuedPacket&&
      uint32_t(now-requestedAt)>=2000&&uint32_t(now-lastCommand)>=2000;
  }
};
}
void requestMtpReturnToMenu();
void cancelMtpReturnToMenu();

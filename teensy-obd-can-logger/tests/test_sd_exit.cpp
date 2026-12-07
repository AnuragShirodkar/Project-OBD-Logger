#include <assert.h>
#include "../TeensyOBDSDLogger/src/mtp/SdExitGuard.h"
#include "../TeensyOBDSDLogger/ExitConfirmation.h"
int main(){
  obd_mtp::SdExitGuard gate;
  assert(!gate.ready(10000,false));
  gate.request(10000);assert(!gate.ready(11999,false));assert(gate.ready(12000,false));
  assert(!gate.ready(12000,true));
  gate.commandFinished(12000);assert(!gate.ready(13999,false));assert(gate.ready(14000,false));
  gate.awaitingUpload(true);assert(!gate.ready(100000,false)); // Cannot time out an open upload.
  gate.awaitingUpload(false);gate.commandFinished(100000);
  assert(!gate.ready(101999,false));assert(gate.ready(102000,false));
  gate.cancel();assert(!gate.ready(200000,false)); // Update preparation cancels exit.
  gate.request(0xFFFFFF00u);gate.commandFinished(0xFFFFFF00u);
  assert(!gate.ready(uint32_t(0xFFFFFF00u+1999u),false));
  assert(gate.ready(uint32_t(0xFFFFFF00u+2000u),false));
  automatic::ExitConfirmation prompt;
  prompt.begin(0);assert(!prompt.yes);
  assert(prompt.update(automatic::UserButton::LongPress,true,2000)==automatic::ExitConfirmation::Cancel);
  prompt.begin(3000);prompt.update(automatic::UserButton::ShortPress,false,3100);
  assert(prompt.update(automatic::UserButton::LongPress,true,5200)==automatic::ExitConfirmation::ConfirmExit);
  prompt.begin(6000);assert(prompt.update(0,false,16000)==automatic::ExitConfirmation::Timeout);
}

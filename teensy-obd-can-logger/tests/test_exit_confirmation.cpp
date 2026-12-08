#include "../TeensyOBDSDLogger/ExitConfirmation.h"
#include "../TeensyOBDSDLogger/RoundDelay.h"
#include <cassert>
#include <cstdio>
int main(){
  using namespace automatic;
  ExitConfirmation warning;
  assert(warning.update(UserButton::LongPress,true,0)==ExitConfirmation::None);
  warning.begin(100);assert(warning.active&&!warning.yes);
  assert(warning.remainingSeconds(100)==10);
  assert(warning.update(0,false,10099)==ExitConfirmation::None);
  assert(warning.remainingSeconds(10099)==1);
  assert(warning.update(0,false,10100)==ExitConfirmation::Timeout&&!warning.active);
  warning.begin(20000);
  assert(warning.update(UserButton::LongPress,true,22000)==ExitConfirmation::Cancel);
  assert(!warning.active); // Holding the default NO never exits.
  warning.begin(30000);
  assert(warning.update(UserButton::ShortPress,false,30100)==ExitConfirmation::None&&warning.yes);
  assert(warning.update(UserButton::ShortPress,false,30200)==ExitConfirmation::None&&!warning.yes);
  assert(warning.update(UserButton::ShortPress,false,30300)==ExitConfirmation::None&&warning.yes);
  assert(warning.update(0,false,40299)==ExitConfirmation::None);
  assert(warning.update(0,false,40300)==ExitConfirmation::Timeout); // YES alone cannot exit.
  warning.begin(50000);warning.update(UserButton::ShortPress,false,50100);
  warning.update(UserButton::Pressed,true,60000);
  assert(warning.update(0,true,60100)==ExitConfirmation::None); // Active hold crosses old deadline.
  assert(warning.update(UserButton::LongPress,true,62000)==ExitConfirmation::ConfirmExit);
  assert(warning.update(UserButton::LongPress,true,63000)==ExitConfirmation::None); // Once only.
  warning.begin(0xffffff00u);
  assert(warning.update(0,false,9743)==ExitConfirmation::None);
  assert(warning.update(0,false,9744)==ExitConfirmation::Timeout);
  warning.begin(1);warning.dismiss();assert(!warning.active&&!warning.yes);

  // Actual debounced presses: the opening tap only opens the warning. A
  // separate tap selects YES, and a separate full hold confirms it. Consuming
  // that hold must not leave another event for Mode 04 or the startup menu.
  UserButton button;button.update(false,0);button.update(false,30);
  button.update(true,100);button.update(true,130);
  button.update(false,200);
  unsigned event=button.update(false,230);assert(event&UserButton::ShortPress);
  warning.begin(230);assert(!warning.yes); // Do not feed the opening tap twice.
  warning.update(button.update(true,300),button.holding(),300);
  warning.update(button.update(true,330),button.holding(),330);
  button.update(false,400);
  event=button.update(false,430);warning.update(event,button.holding(),430);assert(warning.yes);
  event=button.update(true,500);warning.update(event,button.holding(),500);
  event=button.update(true,530,true);warning.update(event,button.holding(),530);
  event=button.update(true,1529);assert(warning.update(event,button.holding(),1529)==ExitConfirmation::None);
  event=button.update(true,1530);assert(warning.update(event,button.holding(),1530)==ExitConfirmation::ConfirmExit);
  assert(!button.holdPending()&&!button.update(true,8000));
  button.update(false,8010);assert(button.update(false,8040)==UserButton::Released);
  // Dismissing an overlay does not restart the independent round wait.
  RoundDelay delay;delay.complete(100);delay.saved(1000);
  warning.begin(2000);assert(warning.update(0,false,12000)==ExitConfirmation::Timeout);
  assert(delay.remainingSeconds(12000)==89&&!delay.poll(100999)&&delay.poll(101000));
  puts("PASS: NO default, 10-second idle cancellation, explicit hold exit, debounce/hold consumption, clock wrap and round-wait continuity");
}

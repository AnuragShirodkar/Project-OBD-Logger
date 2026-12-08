#include "../TeensyOBDSDLogger/RunControl.h"
#include "../TeensyOBDSDLogger/ModeSelection.h"
#include <cassert>
#include <cstdio>
int main(){
  using namespace automatic;
  assert(!durationReached(0,0,0xffffffffu));
  assert(!durationReached(60000,100,60099));assert(durationReached(60000,100,60100));
  assert(durationReached(1000,0xffffff00u,744));
  UserButton b;
  assert(!b.update(true,0)&&!b.update(true,5000));
  b.update(false,5010);assert(b.update(false,5040)==UserButton::Released);
  b.update(true,5050);b.update(false,5055);b.update(true,5060);
  assert(b.update(true,5090)==UserButton::Pressed);assert(b.holding());
  b.update(false,5200);
  assert(b.update(false,5230)==(UserButton::Released|UserButton::ShortPress));
  assert(!b.holding());
  b.update(true,5300);assert(b.update(true,5330)==UserButton::Pressed);
  assert(!b.update(true,7329));assert(b.update(true,7330)==UserButton::LongPress);
  assert(!b.update(true,10000));
  b.update(false,10010);assert(b.update(false,10040)==UserButton::Released);
  // A stalled loop crossing the long threshold must not turn release into a tap.
  b.update(true,11000);assert(b.update(true,11030)==UserButton::Pressed);
  b.update(false,14000);assert(b.update(false,14030)==UserButton::Released);
  UserButton wrap;wrap.update(false,0xfffff000u);wrap.update(false,0xfffff020u);
  wrap.update(true,0xffffff00u);assert(wrap.update(true,0xffffff1eu)==UserButton::Pressed);
  assert(!wrap.update(true,1773));assert(wrap.update(true,1774)==UserButton::LongPress);
  ModeSelection select;assert(!select.update(UserButton::LongPress));
  select.begin();assert(select.active&&select.choice==MenuMode::Sd);
  for(unsigned i=0;i<10000;++i)assert(!select.update(0)); // Idle never starts.
  assert(select.active&&select.choice==MenuMode::Sd);
  assert(!select.update(UserButton::ShortPress)&&select.choice==MenuMode::Can);
  assert(!select.update(UserButton::ShortPress)&&select.choice==MenuMode::Obd);
  assert(!select.update(UserButton::ShortPress)&&select.choice==MenuMode::Sd);
  assert(select.update(UserButton::LongPress)&&!select.active&&select.choice==MenuMode::Sd);
  assert(!select.update(UserButton::LongPress)); // No duplicate confirmation.
  select.begin(false,true);
  assert(!select.update(UserButton::ShortPress)&&select.choice==MenuMode::Obd);
  assert(!select.update(UserButton::ShortPress)&&select.choice==MenuMode::Sd);
  select.begin(false,false);
  assert(!select.update(UserButton::ShortPress)&&select.choice==MenuMode::Sd);
  assert(idleMediaSafe(false,false,0,0,0));
  assert(!idleMediaSafe(true,false,0,0,0));
  assert(!idleMediaSafe(false,true,0,0,0));
  assert(!idleMediaSafe(false,false,1,0,0));
  assert(!idleMediaSafe(false,false,0,1,0));
  assert(!idleMediaSafe(false,false,0,0,1));
  // A real confirmation hold is consumed by selection. Continuing the hold and
  // releasing in operating mode must neither clear DTCs nor switch modes.
  UserButton confirm;ModeSelection menu;menu.begin();
  confirm.update(false,0);confirm.update(false,30);
  confirm.update(true,100);assert(!menu.update(confirm.update(true,130,true)));
  assert(confirm.holdPending());
  assert(!menu.update(confirm.update(true,1129,true))&&menu.active);
  assert(menu.update(confirm.update(true,1130,true))&&!menu.active);
  assert(!confirm.holdPending()); // Do not show HOLD CLEAR for consumed confirmation.
  assert(!confirm.update(true,8000));
  confirm.update(false,8010);assert(confirm.update(false,8040)==UserButton::Released);
  confirm.update(true,9000);confirm.update(true,9030);
  assert(confirm.update(true,11030)==UserButton::LongPress); // A separate hold works.
  puts("PASS: run timing, debounce, explicit hold confirmation, no idle start, no hold carryover and clock wrap");
}

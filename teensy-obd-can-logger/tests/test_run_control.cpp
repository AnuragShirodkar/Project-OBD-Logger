#include "../TeensyOBDSDLogger/RunControl.h"
#include "../TeensyOBDSDLogger/ModeSelection.h"
#include <cassert>
#include <cstdio>
int main(){
  using namespace automatic;
  assert(!durationReached(0,0,0xffffffffu));
  assert(!durationReached(60000,100,60099));assert(durationReached(60000,100,60100));
  assert(durationReached(1000,0xffffff00u,744));
  RequestSpacing spacing;assert(spacing.ready(0));spacing.submitted(100);
  assert(!spacing.ready(108));assert(spacing.ready(110));
  spacing.submitted(0xfffffffau);assert(!spacing.ready(3));assert(spacing.ready(4));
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
  ModeSelection select;assert(!select.due(99999));
  select.begin(100);assert(select.active&&!select.can&&select.seconds(100)==5);
  assert(!select.due(5099)&&select.due(5100));
  select.tap(5000);assert(select.can&&!select.due(9999)&&select.due(10000));
  select.hold(9000);assert(!select.due(13999)&&select.due(14000));
  select.tap(13000);assert(!select.can&&select.seconds(17001)==1);
  select.begin(0xffffff00u);assert(!select.due(4743)&&select.due(4744));
  puts("PASS: run timing, debounce, short/long exclusion, boot hold, five-second selection and clock wrap");
}

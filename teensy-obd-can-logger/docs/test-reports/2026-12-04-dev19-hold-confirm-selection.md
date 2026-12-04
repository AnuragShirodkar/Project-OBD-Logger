# Dev19: explicit two-second startup confirmation

Date: 2026-12-04. Firmware: 1.2.1-dev19.

When both named configs exist, short press changes the framed OBD/CAN selection;
two-second hold confirms. Removed the five-second timer and automatic idle
selection. The OLED centre badge shows 2s or HOLD. One-config automatic startup,
configured startup delay after confirmation, active-run short-press mode switching
and separate OBD Mode 04 holds remain unchanged. Flowcharts remain unchanged.

Confirmation is consumed inside the selection branch. UserButton retains its
already-fired latch across startup, so continued holding and the following
release cannot queue Mode 04 or switch modes. HOLD CLEAR is displayed only for a
fresh hold whose long action has not fired, not for a consumed confirmation.

Host tests passed with -Wall -Wextra -Werror: no start from repeated idle service,
short-press toggling, explicit confirmation, no duplicate confirmation, exact
two-second boundary, no carryover event or clear prompt, release/rearm, debounce,
boot hold and counter wrap. The full Teensy 4.1 Serial+MTP build passed with only
the existing FlexCAN_T4 strncpy warning. No additional broad regression reruns
were needed after the selection-only changes.

Installed the final image on SkiDrive_1757338 via fresh prepare_update/ready
verification, single-target bootloader detection and hidden CLI programming.
Final USB readback on COM8 confirms firmware 1.2.1-dev19 and hardware
SKIDRIVE_T41_PROTO_A. During an eight-second query period after reboot, snapshots
remained in preselection: operating_mode unknown, state not_prepared, no stop
reason, SD mounted, OLED ready, no logging fault and zero SD/log/capture drops.
This is expected until a confirmation hold. It is not a disconnected-device error.

Config files were not edited. Update preparation while a selector is active can
validate/prepare the highlighted configuration and finalize an empty log, without
requiring the customer to manually start recording first. No live ECU/CAN traffic
was used in these checks. Physical on-screen appearance, confirmation in each
mode and actual clear requests still require the corresponding button/ECU checks.

Final HEX SHA-256:
`2c2c9b047b547ebfd02cfd1300ca63f8441e5d3cfbd4af151be4e0b5fbf09b43`.

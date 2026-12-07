# dev22 exit-warning validation — 2026-12-07

## Scope

User approved: NO selected first; a short press toggles YES/NO; a separate two-second hold confirms; YES safely closes the current recording before showing the mode menu; ten seconds without input cancels the warning while recording continues. Protection applies to both OBD and CAN. The previously deferred CLEAR OK change from three seconds to two seconds is included; that focused change was committed and pushed separately as 7a9210b.

The warning is an overlay. It does not reset recording time, file sequence, counters, the scheduler or the optional OBD round countdown. A confirmed exit stops scheduling, finishes the current transaction within its normal deadlines, freezes CAN, drains software queues, writes the footer and closes. Only a clean close opens CAN/OBD/SD selection. SD remains hidden until deliberately selected. New input is ignored while a confirmed exit is awaiting closure. Real faults, explicit serial stop/update preparation and duration limits retain precedence. Confirmation events are consumed so they cannot also send Mode 04 or select a menu entry.

No JSON key or USB reply field changed. The single pin-40 button, OLED wiring, CAN settings, 32 KiB-per-file limits and 256-entry OBD limit are unchanged. No flowcharts or old OBD-only files were edited by this task. Unrelated user modifications were preserved.

## Checks performed

- Full test.ps1 passed: 23 host executables including the layout reporter, followed by Teensy 4.1 Serial+MTP compilation.
- New exit tests covered NO default, holding NO to cancel, tap selection of either answer, YES without hold timing out, exact ten-second inactivity, fresh-input deadline reset, hold crossing the previous deadline, single confirmation, clock wrap, dismiss and actual debounced tap/tap/hold/release events without hold carryover.
- Independent round-delay state kept its original expiry through warning cancellation.
- Mode 04 tests passed at the 1999/2000 ms success boundary and across wrap; the existing 900 ms failure timing and per-ECU confirmation checks remained valid.
- Existing parser, ISO-TP, early completion, multi-ECU, fixed initial timeout, discovery, capture queue, storage, rotation, MTP visibility and USB protocol tests passed.
- A final firmware rebuild passed after refining warning-screen spacing, pending-exit input priority, SAVING feedback and serial answer-selection reporting.
- Relevant changes passed git diff --check.

The known FlexCAN_T4 strncpy warning remains in the installed library; no library files were changed. Layout-rule coverage remains 38/64 (59.4%), not an overall certification/compliance measurement.

## Build identification

- Firmware: 1.2.1-dev22.
- HEX SHA-256: 235B0F6F5029903C9A9D9ECF474B870C28A3AAB8814C1CF1B85FEE31A57479C1.
- FLASH code: 174504 bytes; data: 30764; headers: 8744.
- RAM1 variables: 220416 bytes; code: 171528; padding: 25080; free local space: 107264.
- RAM2 variables: 28800 bytes; remaining malloc/new space: 495488.
- Link figures do not measure runtime PSRAM occupancy.

## Deployment and remaining physical tests

The implementation task built dev22 without flashing. The subsequent user-requested installation is recorded below. No SD configuration was edited, signed package created or software-team message sent by these tasks.

Bench checks still required: screen readability/rounded selection on the 128x32 OLED; continued CAN/OBD recording while warning is open; NO and timeout preserving the same file; YES waiting for active ISO-TP completion and closing before menu; SD not exposed until selected; direct Mode 04 versus warning-confirmation holds; OBD round wait not restarting; fault/update/serial-stop priority; and closure failure blocking restart. Host button/timer tests do not establish these live hardware results or loss-free capture under traffic.

## Subsequent USB installation — 2026-12-07

The user requested flashing and confirmed USB-only power, disconnected CAN wiring and completed SD transfers. COM8 identified SkiDrive_1757338 / SKIDRIVE_T41_PROTO_A. Fresh dev21 preparation/status replies reported operating_mode sd, state ready, CAN ESR1 0, SD mounted, OLED ready and zero logging faults, SD failures, log drops and capture drops. The previous stopped run's reason was User requested stop.

The HEX SHA-256 matched the dev22 build recorded above. The 134-baud trigger entered HalfKay and exactly one recovery target was found. The hidden command-line loader successfully programmed 214016 bytes (2.6% usage) and rebooted; no graphical loader was launched.

Post-restart USB confirmed:

```
id: SkiDrive_1757338
firmware: 1.2.1-dev22
hardware: SKIDRIVE_T41_PROTO_A
operating_mode: obd
state: not_prepared
sd_mounted: true
oled_ready: true
logging_fault: false
sd_failures: 0
log_drops: 0
capture_drops: 0
can_esr1: 262272
stop_reason: none
```

OBD mode had been entered by the time of the query; no physical button actions were observed by the installation tool. The nonzero CAN status is retained here rather than described as a clean live-CAN result. CAN was disconnected under the user's confirmation, and this check establishes firmware/identity and USB-reported recording counters, not successful ECU communication. No CAN traffic comparison or physical warning-screen test was performed. No SD configuration or existing recording was deleted or overwritten by the installation procedure. Preparation replies, upload output and post-restart replies remain under ignored build/dev22-bench.

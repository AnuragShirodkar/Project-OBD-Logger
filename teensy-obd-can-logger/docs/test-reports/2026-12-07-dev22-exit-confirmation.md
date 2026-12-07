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

This task did not flash a logger, edit its SD configuration, create a signed update package or contact the software team. The last verified installed version in this chat remains dev21. The new compile is ready for a separately requested installation.

Bench checks still required: screen readability/rounded selection on the 128x32 OLED; continued CAN/OBD recording while warning is open; NO and timeout preserving the same file; YES waiting for active ISO-TP completion and closing before menu; SD not exposed until selected; direct Mode 04 versus warning-confirmation holds; OBD round wait not restarting; fault/update/serial-stop priority; and closure failure blocking restart. Host button/timer tests do not establish these live hardware results or loss-free capture under traffic.

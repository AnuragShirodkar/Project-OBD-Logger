# dev21 OBD round-delay checks — 2026-12-04

## Implemented behaviour

Optional OBD-only top-level round_delay_sec, whole seconds 0–86400, default 0. One round visits every enabled configured request in list order. After the last transaction completes, queued round output is written/flushed; only then does the delay start. Timeout and negative replies count as completed attempts, not successful measurements. Startup discovery is separate. Normal 70 ms initial reply and extended ISO-TP/pending limits remain unchanged.

While intentionally paused, automatic polling/probes are withheld, OLED shows WAIT plus remaining seconds, and stale reply age does not falsely indicate link loss. USB/button services and raw receive capture continue. Explicit Mode 04 can still run. Stop/switch/update paths remain active; run duration includes waiting. Integrity failures stop capture. Controller recovery resets the partial round and re-discovery restarts the enabled list.

CAN configuration and recording are unchanged; CAN rejects round_delay_sec. Existing OBD configs without the key remain continuous. Project OBD examples explicitly use 0; a new 15-request example uses 100. Device SD settings were not edited in this task. No flowcharts or old-project source were changed.

## Checks performed

- Full test.ps1 succeeded: 22 host programs including the layout reporter, then the Teensy 4.1 Serial+MTP build.
- New round-delay tests: fifteen requests before pause, save gate before countdown, exact 100-second expiry, return to the first request, disabled tail entries, default/zero, one-day maximum, counter wrap, reset/cancellation.
- Config parser tests: accepts OBD 100/86400 and absent default 0; rejects negative, fractional, excessive, boolean, string and null values; rejects this key in CAN mode.
- After adding the 15-request example to the parser fixture list, configuration and round-delay tests were rerun successfully.
- Existing core tests cover early 6/15 ms replies, multi-ECU completion, 70 ms boundary, pending/multi-frame handling, capture queues, storage paths, mode selection, safe closure, rotation and USB reply schema.
- git diff --check passed for the relevant changes.

Firmware version: 1.2.1-dev21.

HEX SHA-256: 62E390CF9BDB62EA561B5B1205810389D02BCCEE606735BD5A386279E9E7E3F4.

Build report: FLASH code 173480, data 29740, headers 8744 bytes; RAM1 variables 219392, local space 108288; RAM2 variables 28800, remaining malloc/new space 495488. Runtime PSRAM usage is not measured by these link figures. The known installed FlexCAN_T4 strncpy warning remains; the library was not modified. Layout coverage remains 38/64 and is not a certification percentage.

## Deployment and remaining validation

The initial implementation task compiled the firmware without flashing or changing SD settings. The subsequent user-requested dev21 installation is recorded below. Live bench tests still need to verify the 100-second delay after actual round save, OLED countdown, no false link-loss indication, stop/mode switch/Mode 04 during waiting, SD write failures and connection loss/recovery. A host save-gate test is not proof of power-loss-safe SD persistence.

## Subsequent USB installation — 2026-12-04

The user explicitly requested flashing dev21. COM8 identified SkiDrive_1757338 on standard prototype hardware SKIDRIVE_T41_PROTO_A. Fresh dev20 identity and preparation replies reported operating_mode sd, state ready, CAN ESR1 0, SD mounted, OLED ready and zero logging faults, SD failures, log drops and capture drops. No log was open; CAN had not started in this idle SD session.

The compiled HEX matched the SHA-256 recorded above. The 134-baud trigger entered HalfKay; exactly one recovery target was present. The hidden command-line loader successfully programmed 211968 bytes (2.6% usage) and rebooted. No graphical loader was launched.

Post-restart device_info/update_status confirmed:

```
id: SkiDrive_1757338
firmware: 1.2.1-dev21
hardware: SKIDRIVE_T41_PROTO_A
operating_mode: unknown
state: not_prepared
sd_mounted: true
oled_ready: true
logging_fault: false
sd_failures: 0
log_drops: 0
capture_drops: 0
can_esr1: 0
stop_reason: none
```

The logger was left at the startup CAN/OBD/SD selector, without starting CAN. No SD configurations or recordings were edited or deleted during this installation. Existing OBD configuration without round_delay_sec remains continuous; enabling the pause requires adding the desired nonzero value to that configuration. This installation verifies version/identity and USB-reported health, not live ECU round timing or physical button/OLED appearance. Raw preparation/status replies and loader output remain under ignored build/dev21-bench.

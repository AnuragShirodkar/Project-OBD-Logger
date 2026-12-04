# dev20 USB installation and regression evidence — 2026-12-04

## Scope

Approved changes: explicit CAN/OBD/SD selection with SD initially highlighted and a two-second confirmation hold; event-based time zero; sequential OBD requests with a fixed 70 ms initial window and longer ISO-TP/pending handling; no automatic SD transition on communication loss. Each config independently retains its 32768-byte limit, with up to 256 unique OBD jobs. No flowcharts, old OBD-only code or unrelated presenter documents were changed.

Source commits, each pushed separately to Anurag then Skillicon:

- 73a3742: first-event timestamps.
- 0c172f1: continuous sequential polling and initial deadline.
- 675a8ac: explicit SD selection and communication recovery.

## Automated checks

`test.ps1` completed successfully: 21 compiled host programs, including the layout-coverage reporter, plus the Teensy 4.1 Serial+MTP firmware build. Checks include configuration migration/limits, 256-job cyclic ordering, support filtering, 6/15 ms early completion, multiple expected responders, exact 70 ms initial deadline, late replies, long VIN/pending replies, capture queues, storage paths, ASC formatting, selection/hold/debounce, SD idle-safety conditions and recovery halt/drain gating.

The coverage reporter found rules for 38/64 configured example jobs (59.4%). This measures installed layout rules only, not standards compliance or certification. A known FlexCAN_T4 strncpy warning remains in the installed library. No installed library was edited.

Final firmware build:

- Version: 1.2.1-dev20.
- HEX SHA-256: E41DABCB7BED48D6CAB57438DDAAFF1CDC0FE0B40960E3EDB76F7864CDA6382C.
- Loader reported 210944 programmed bytes, 2.6% usage.
- Link report: RAM1 variables 219360 bytes, code 169416, padding 27192, local space 108320; RAM2 variables 28800, remaining heap space 495488. External capture/text buffers allocate only after a logging configuration is selected; these link numbers are not a runtime PSRAM measurement.

## Physical USB installation

User authorized installation with USB only and CAN disconnected. Fresh dev19 USB replies confirmed SkiDrive_1757338 / SKIDRIVE_T41_PROTO_A, ready, zero SD failures/log drops/capture drops and no logging fault. The previously stopped dev19 run had reason Transmission unconfirmed; stopping CAN and saving log.

After fresh preparation checks, the existing 134-baud bootloader trigger was used. Exactly one HalfKay parent was detected. The hidden command-line loader exited successfully with Programming and Booting. No graphical Teensy loader was launched.

Post-restart USB on COM8 confirmed:

```
id: SkiDrive_1757338
firmware: 1.2.1-dev20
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

This is the idle startup selector, without CAN initialization. Deliberate serial stop then confirmed:

```
operating_mode: sd
state: ready
logging_fault: false
sd_failures: 0
log_drops: 0
capture_drops: 0
can_esr1: 0
stop_reason: SD access selected before recording
```

Windows MTP listed LOGS, CONFIG, CAN_LOG and OBD_LOG. The unit was left in deliberate SD access. Finish file transfers and restart to return to the menu. The test validates the serial route into idle SD access; it does not establish physical button confirmation.

## Configuration preservation

Both named SD configurations were backed up before installation. An attempted MTP overwrite of config_obd.json did not pass hash read-back, so it was not claimed as deployed. After the firmware restart, fresh copies of both files exactly matched their original backups:

- config_obd.json: 22D1720652C6CA50DFB49E3D6926CCCEEE1FA466DE1CCBABE89D99C137BDA215.
- config_can.json: 0EE88D1C89C0D110F3617B0DFFBB7542245E51AC8FA472EBB3E54F2C32255381.

The actual OBD file retains requests 02 03 00 and 02 04 00 and legacy interval_ms 1000 fields. Dev20 accepts but ignores those fields; they no longer impose a wait. The project config examples omit them. Response timeout remains 70. No existing recordings or configuration files were deleted. Local raw USB snapshots, loader output and configuration backups are retained under ignored build/dev20-bench; they are not release artifacts.

## Remaining live bench checks

- Visually confirm the rounded SD-first menu, disabled choices, taps and separate two-second holds; verify confirmation cannot also send Mode 04.
- Confirm runtime menu browsing keeps capture active and a confirmed mode switch saves/closes first.
- Compare live CAN and OBD first-frame/request zero timestamps against simultaneous Kvaser captures, including rotation.
- Disconnect/reconnect ECU communications while retaining power. Verify same-mode recovery, new discovery after OBD contact returns and explicit controller-restart gap warnings.
- Check real multi-ECU early completion and pending/multi-frame handling. Host tests do not prove actual timing under SD/bus load.
- Test full card, write failures, sustained load, drops and overruns. Restart gaps are separate evidence and must not be described as loss-free capture.

No vehicle/CAN traffic test, physical OLED screenshot review or backup-power shutdown test was performed in this USB-only installation.

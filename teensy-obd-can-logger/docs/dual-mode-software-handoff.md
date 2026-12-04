# SkiDrive dev19 — two configurations and one-button mode selection

Firmware candidate: 1.2.1-dev19. See the dated dev19 test report for actual upload
and bench evidence. This is one CAN channel and one selected mode at a time.
No flowcharts were generated or changed for this update.

## Changes required in the Windows configuration software

1. Save OBD settings as /CONFIG/config_obd.json and CAN settings as
   /CONFIG/config_can.json on the selected logger. Keep the other mode's file.
   The user may keep either file alone or both together.
2. Generate version 2 with operating_mode obd or can matching the filename.
   Schema fields remain unchanged. Each file is at most 32768 UTF-8 bytes; OBD
   permits 1–256 unique requests. Use response_timeout_ms 70 in the OBD UI.
   CAN has no OBD request/address/response-time fields and no implemented JSON
   ID filters. Unknown keys remain errors, not silently ignored options.
3. When both named files exist, tell the user to choose on the OLED with a short
   pin-40 press, then hold two seconds to confirm (initial highlight OBD).
   Idle time never starts a mode automatically when both files exist.
   With one valid named file, that mode starts without a selection screen.
4. Enumerate new recordings from OBD_LOG/*.ASC and CAN_LOG/*.ASC. Continue reading
   old LOGS/root TXT/ASC files without moving or deleting them. Preserve directory
   identity when downloading to avoid basename collisions.
5. Transfer files only when storage is exposed after safe recording closure.
   Finish and verify file transfers, then restart to load the settings. The device
   is MTP, not necessarily a Windows drive letter. Bind transfers to the selected
   hardware-derived ID when multiple loggers are connected.

## Button and OLED behavior

Short press is recognized on debounced release, before the two-second hold
threshold. During startup selection it toggles the highlighted mode; a separate
two-second hold confirms. That hold/release is consumed and cannot send Mode 04
or switch modes after startup. During a run (including discovery), a tap requests the other named
mode. Missing other config leaves the current run active. Existing but invalid
other config stops at CONFIG ERROR after the current file safely closes.

The current transaction is allowed to finish, then CAN halt acknowledgement,
queue drain, summary, footer and file-close checks must succeed before switching.
No SD storage is exposed between runs. Per-run counters and elapsed time restart;
the hardware ID, USB device and firmware version remain unchanged. Integrity faults
block the transition. Update preparation overrides a pending mode change.

Two-second hold triggers Mode 04 only in OBD operation; selection and CAN mode
cannot clear faults. Long-hold release cannot also switch mode. The dedicated
SD-access button and unused LED patterns are removed. Normal top mode/activity
badges, alternating firmware/SD right badge, and bottom connection line remain.
Selection shows SEL, 2s/HOLD and framed OBD/CAN. SWITCHING shows while
saving before a transition; CONFIG ERROR identifies invalid selected settings.

After SD exposure, a button press cannot restart recording or withdraw the card
from Windows. Finish transfers and reboot. Missing OLED does not stop recording;
both-file startup still waits for a two-second confirmation hold, with selection
notices also sent to USB serial. One-file auto-start is unchanged. Product UI
should explain this if the display fails.

## Log format

Both modes now write ASC event rows, not OBD TXT files with a changed extension.
Metadata includes product, full firmware version, stable logger ID, filename,
mode, bitrate and config fingerprint. OBD address/request count are comments.
No calendar date is invented. Frame timestamps are run-elapsed seconds; request,
readiness and error comments explicitly retain power-on milliseconds.

OBD exports Tx request/Flow Control submissions and Rx frames matching the OBD
address filter, including late/unmatched/malformed data frames retained by the
controller. Completed payload/readiness/error text is // commentary. Passive CAN
exports accepted standard/extended/remote Rx frames and transmits no ACK or OBD.
Tx means mailbox submission, not an ECU response or confirmed physical delivery.
Controller-rejected electrical errors are counters, not fabricated frame records.

Each file is capped at 250,000,000 bytes including header/footer. Begin/End
Triggerblock markers surround clean segments; rotation preserves that run's time
origin. A write failure or power loss can leave a missing footer/incomplete file.
Independent python-can fixture import passes for OBD Tx/Rx and mixed CAN Rx/RTR;
validate real files in the team's intended Kvaser/Vector reader before claiming
full compatibility. Some readers may expect a date; do not invent one silently.

## Compatibility and limits

When neither named config exists, retain CONFIG/config.json then root config.json
legacy precedence. Named files win by presence even if invalid. No automatic
supported-PID default fallback is enabled. Do not silently substitute modes after
invalid JSON or filename/mode mismatch.

The USB update contract is unchanged: see firmware-package/firmware-update-usb.md.
The ID is SkiDrive_<hardware number>, hardware SKIDRIVE_T41_PROTO_A, product
SkiDrive, legacy device_type OBD_LOGGER, flash_enabled false. operating_mode is
unknown during preselection and becomes obd/can after a valid config loads. Do
not treat an unconfirmed selection as a disconnected device or assume a five-second
startup deadline. USB queries continue; prepare_update can prepare the highlighted
config without a manual recording confirmation. Eight OBD
responders, Classical CAN only, PSRAM buffers, serialized requests and timing
policies remain unchanged. Normal firmware signing and recovery rules still apply.

A quiet CAN bus still stops after more than three seconds, even when connected
or run_duration_ms is zero. Another active CAN node is needed to ACK a bench
transmitter while SkiDrive is passive. Backup-power shutdown remains pending.

## Required physical validation

Test both-file selection/hold confirmation, idle-without-auto-start, either file alone, invalid selected config,
mode/filename mismatch, short taps versus long holds, no accidental clear during
selection/CAN, repeated OBD-to-CAN-to-OBD transitions with traffic and bitrate
changes, SD/stop failure blocking, file rotation, update cancellation of a switch,
SD exposure ownership, missing OLED and simultaneous Kvaser comparison. USB-only
startup/upload checks do not establish those live CAN and physical-button results.

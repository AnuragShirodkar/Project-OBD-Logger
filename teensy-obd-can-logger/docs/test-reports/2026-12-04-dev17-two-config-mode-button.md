# SkiDrive dev17: two configs, shared button and ASC logs

Date: 2026-12-04. Installed firmware: `1.2.1-dev17`.

## Implemented behavior

- Named configs: `/CONFIG/config_obd.json` and `/CONFIG/config_can.json`.
- Both present: OLED selection starts with OBD highlighted; a short press changes
  selection; five idle seconds starts the selected configuration. Holding pauses
  selection and cannot send Mode 04. One named file starts its own valid mode.
- During recording/discovery, short release requests the other mode. Complete
  the transaction, halt CAN, drain receive/text queues, write summary/footer,
  flush and close. Start the new mode only after a clean integrity gate, without
  exposing SD to the host in between. A missing other config leaves the run
  active; an invalid destination blocks startup after safe closure.
- Long hold in OBD queues Mode 04. Long release never also triggers a mode switch.
  CAN/selection long holds cannot clear faults. Boot-held buttons must be released.
- New logs use `/OBD_LOG/*.ASC` and `/CAN_LOG/*.ASC`; metadata and elapsed times
  are retained. OBD adds actual Tx submissions/Rx frame rows and human explanations
  as ASC comments. Each comment fragment ends with a newline so rotation cannot
  create an uncommented payload continuation. No calendar date is fabricated.
- Files retain the 250,000,000-byte cap and non-overwriting mode/serial sequences.
- Legacy config.json loading remains only when neither named file exists.
  Old configs, root/LOGS recordings and the old OBD-only project are unchanged.
- Removed the inactive dedicated stop-button class, superseded Mode4Button,
  unused external LED feedback functions and inactive generic LogReport header.
- The current flowcharts and presenter documents were not updated for this build.

See [SD layout](../sd-folder-layout.md) and
[Windows handoff](../dual-mode-software-handoff.md) for the new software paths.

## Host and build verification

All 17 C++ regression executables passed with `-Wall -Wextra -Werror`, plus the
configured-layout coverage reporter and the Teensy Serial+MTP build. Tests cover
debounce, boot-held button, short/long exclusion, delayed release, timer wrap,
five-second selection/reselection, new storage paths, existing configuration
limits, discovery/transport and update-closure gates. These are host tests, not
evidence of pressing a real button on a loaded CAN network.

New OBD ASC tests preserve all 4,095 assembled payload bytes across independently
commented fragments and verify Tx formatting. Independent python-can ASCReader
imports the OBD fixture as exactly one Tx and one Rx with correct bytes/timestamps,
ignoring comments. Existing mixed standard/extended/data/remote CAN fixture also
imports successfully. The final ASC-comment correction was retested and rebuilt.

The runner now uses neutral names for the two update-related host executables;
Windows' installer-name behavior stalled the old test filenames. These are local
test binaries, not changes to the firmware update package protocol.

Final compiler output retains only the existing FlexCAN_T4 strncpy warning.
Link memory report:

- FLASH code 167272 bytes; data 33836; headers 8808; free for files 7916548.
- RAM1 variables 223424 bytes; code 164296; padding 32312; locals free 104256.
- RAM2 variables 28800 bytes; malloc/new free 495488.
- Existing PSRAM queue capacities remain unchanged. These link figures are not
  measured peak runtime stack/parser memory or a high-load recording result.

Uploaded HEX SHA-256:
`67c6dbbce78b1252115bd2819d929e3bb29d854c61936669ea210555efeb1404`.

## Physical USB-only installation

The user confirmed the logger connected to PC without CAN communication.
Verified the existing unit on COM8 as SkiDrive_1757338, dev16,
SKIDRIVE_T41_PROTO_A, ready, with SD/OLED available and zero SD/log/capture drops.
Sent prepare_update and required a fresh matching ready snapshot before the
134-baud bootloader trigger. Confirmed one HalfKay target and programmed the final
HEX using the standalone CLI in a hidden process, without a graphical loader.
The CLI returned success and rebooted the application.

Before programming, backed up the existing `/CONFIG/config.json` locally.
Created config_obd.json by preserving its two requests, bitrate, timing and
address settings and selecting schema 2 / obd. Added config_can.json with the
same 500000 bitrate. Both SD copies were read back and SHA-256 matched. The
legacy file was retained, not overwritten or deleted.

The user confirmed selecting CAN with the button on the new startup screen.
Post-upload USB replies report:

- ID SkiDrive_1757338, firmware 1.2.1-dev17, hardware SKIDRIVE_T41_PROTO_A.
- operating_mode can, state ready, sd_mounted true, oled_ready true.
- logging_fault false; sd_failures, log_drops and capture_drops all zero.
- stop_reason: No CAN traffic for more than 3 seconds (expected with CAN absent).

MTP exposes CONFIG, OBD_LOG, CAN_LOG and the preserved old LOGS. Retrieved
`/CAN_LOG/01_CAN_1757338.ASC` (1536 bytes). Its metadata identifies dev17 and CAN,
it contains zero expected CAN frames, final zero-drop counters and End Triggerblock.
Independent ASCReader import confirms zero frames and clean structure.

## Remaining device tests

Actual OBD Tx/Rx ASC capture, default-OBD/no-button startup timing, either named
file alone, invalid/mismatched selected configs, repeated OBD-to-CAN-to-OBD
switches with active traffic and bitrate changes, real long-hold clear confirmation,
fault-blocked switching, rotation under load, missing OLED and concurrent Kvaser
comparison remain physical bench checks. No claim of verified live switching,
loss-free maximum load, full tool compatibility or standards certification is made.
Once SD is exposed, restart after transfers; the button does not withdraw host
storage or restart recording while Windows may still own files.

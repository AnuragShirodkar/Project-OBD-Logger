# Dev18: framed OLED mode selection

Date: 2026-12-04. Firmware: 1.2.1-dev18.

The startup selector now displays OBD and CAN in fixed positions with a rounded
outline around the selected mode, replacing `>`. Text size remains 2. Labels
start at (12,14) and (80,14). The selected outline is (5,11,50,20) or
(73,11,50,20), radius 3; both fit the 128x32 screen with space below the top
badges. SEL, countdown and SD badges remain at the top.

No changes to five-second idle selection, short/long button rules, mode switching,
logging, config files or USB protocol. Short firmware badge remains V1.2.1;
the full USB/header build string is now 1.2.1-dev18. No flowcharts were changed.

Teensy 4.1 Serial+MTP build succeeded. The compiler retains the existing
FlexCAN_T4 strncpy warning. No new unit tests were added for this small drawing
change; pixel bounds were reviewed directly and the real board was uploaded.

Verified SkiDrive_1757338/dev17 was ready with no SD/log/capture errors, sent
prepare_update, required a fresh ready reply and entered the single target's
bootloader. Installed using the hidden standalone CLI, which reported successful
programming and boot. After USB re-enumeration on COM8, device_info/update_status
reported SkiDrive_1757338, hardware SKIDRIVE_T41_PROTO_A, firmware 1.2.1-dev18,
SD mounted, OLED responding and no reported logging fault or drop counters.
The observed snapshot was in preselection (operating_mode unknown), not a live
CAN recording validation. On-screen appearance still requires the user's visual
check; USB OLED-ready does not by itself prove every pixel is displayed correctly.
No SD configs or recordings were modified during this upload.

HEX SHA-256:
`25f6dca94ea3e1e716a642367560e339d4fdc0e475bedb67b7cc3eeea9e24c4e`.

# SkiDrive SD layout — dev20

Exact paths:

```
/CONFIG/config_obd.json
/CONFIG/config_can.json
/OBD_LOG/01_OBD_<serial>.ASC
/CAN_LOG/01_CAN_<serial>.ASC
```

Each config independently has a 32768-byte limit, not half of a shared limit. New software should generate version 2 with matching operating_mode. OBD accepts up to 256 unique requests; interval_ms is no longer needed, and old valid values are ignored. The initial response timeout is fixed at 70 ms.

Firmware creates CONFIG, OBD_LOG and CAN_LOG. A file blocking a required directory is an error and is never overwritten. Recordings use the next unused sequence for their mode and rotate before 250000000 bytes including header/footer. Old LOGS/root recordings and legacy configurations remain untouched.

Every boot shows CAN/OBD/SD with SD framed first. Tap cycles available modes, hold 2 seconds confirms. Missing logging files disable their choices; SD always remains selectable. A single logging file does not bypass selection. Named files take precedence by presence; with neither, legacy CONFIG/config.json then root config.json is considered. An invalid selected file shows CONFIG ERROR without CAN start or a silent fallback. Tap to reopen the menu, select SD to correct settings, then restart.

During recording, a tap opens the menu while capture continues. Confirming another logging mode completes the current exchange, halts CAN, drains queues, saves and closes the current file, then loads the new config only after clean closure. Each new recording resets its time origin. Confirming SD closes safely then exposes storage. A direct long OBD hold outside the menu queues Mode 04; a confirmation hold cannot clear faults.

Traffic silence never exposes storage. CAN stays listening; OBD attempts communication recovery. Actual logging-integrity faults stop capture and require deliberate SD selection or restart. Explicit serial stop/close or update preparation also requests storage access. After USB MTP exposure, complete transfers and restart before recording; storage is not withdrawn from the host by button presses.

ASC metadata and explanations use // comments. Real frame rows contain elapsed seconds, channel, ID, Tx/Rx, d/r, DLC and data. CAN zero is the first captured frame; OBD zero is the first submitted request. Pre-request OBD matching frames are marked power-on-time comments. Clean segments have Begin/End Triggerblock. Rotation/recovery keep the origin. Tx is mailbox submission, not confirmed physical delivery. Controller restart gaps and integrity counters must be reviewed when evaluating capture completeness.

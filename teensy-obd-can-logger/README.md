# SkiDrive OBD/CAN Logger

Current firmware: **1.2.1-dev29**. One Classical CAN channel, one selected mode at a time. The previous OBD-only project is preserved separately. Flowchart PDFs describe their dated firmware snapshots and have not been changed for this update.

## Startup and the single button

Every boot shows **CAN / OBD / SD**, with a rounded frame initially around **SD**. There is no automatic countdown, even with one configuration file. A short press cycles available choices; a separate **1-second hold confirms**. Missing logging configurations are crossed out/skipped. SD access does not need a configuration or CAN connection.

During OBD or CAN operation, a short press first shows **Exit logging? YES / NO**, with **NO selected**. Tap toggles the answer; a separate **1-second hold confirms**. Recording, receive capture and any OBD round timer continue while this warning is open. Confirming NO or leaving it without input for **10 seconds** dismisses it without restarting the recording or resetting the round timer. Confirming YES stops new requests, finishes the active exchange, halts CAN, drains queues and saves/closes the log before opening CAN/OBD/SD selection. Only clean closure permits selecting a new recording; selecting the same mode starts a new file and time origin. SD remains hidden until deliberately selected. See [exit protection](docs/exit-confirmation.md).

Outside the warning and selection menu, a 2-second hold in OBD operation queues **Mode 04**, which clears emissions diagnostic information. Warning and selection confirmation holds are consumed and cannot also clear faults. CLEAR OK now lasts two seconds, without pausing recording; CLEAR FAIL remains 900 ms. CAN and SD never send Mode 04. A button held at boot must first be released. Button: normally open, pin 40 to GND, INPUT_PULLUP. No separate SD button or external LEDs are used.

## Configuration and storage

- `/CONFIG/config_obd.json`: version 2, `operating_mode: "obd"`.
- `/CONFIG/config_can.json`: version 2, `operating_mode: "can"`.
- `/OBD_LOG/01_OBD_<serial>.LOG`: OBD recordings.
- `/CAN_LOG/01_CAN_<serial>.ASC`: passive CAN recordings.

**Each configuration has its own 32 KiB (32768-byte) maximum**, including whitespace. This is not a shared allowance. OBD permits up to 256 unique explicit requests. An empty or omitted requests array in an otherwise valid OBD configuration selects automatic supported-identifier polling (Modes 01/02/06/09). Null or malformed requests remain errors. Copy the named examples from this folder, preserving vehicle-specific requests. Named files take precedence by presence. Only when neither exists is the legacy `/CONFIG/config.json`, then `/config.json`, considered. Invalid selected files show CONFIG ERROR and do not start CAN; they do not cause a silent mode substitution or default PID scan. Select SD to correct them, then return through the SD exit confirmation or restart.

Existing configurations and logs are never deleted or moved. The next unused mode-specific sequence is used. Files rotate before exceeding 250,000,000 bytes including metadata/footer. Rotation preserves the recording's timestamp origin and counters.

## OBD polling

The firmware first discovers per-ECU support maps for Modes 01, 02 (freeze frame 00), 06 and 09. It follows advertised ranges through E0, with bounded retries and up to eight observed responders. Each service's initial support request has one 70 ms collection window. Later advertised support-map requests can finish as soon as all expected responders complete; unknown evidence or inventory overflow keeps the full window. This discovers responding ECUs, not every ECU physically installed in a vehicle. Discovery sends `02 02 00` immediately after `02 00 00`. A nonzero fault code confirms frame 00 is stored. If every discovered ECU explicitly returns zero and the inventory is complete, configured and automatic polling skip other frame 00 data requests for this scan. A missing or invalid reply leaves storage uncertain. After unanimous empty replies, recording continues even with no enabled jobs. Every 30 seconds the logger checks `02 02 00` at the next idle transaction slot, including during a round delay. A saved DTC triggers fresh Mode 02 support discovery and enables eligible frame 00 jobs in the same log. PID support filtering still applies independently. Missing maps, silence and inventory overflow remain uncertain, rather than unsupported.

Enabled requests then run continuously in round-robin order, **one transaction at a time**, without a per-job interval or extra 10 ms request gap. The initial-response deadline is **70 ms from submission**, not reloaded by each initial reply. When every expected ECU has completed a terminal reply, the next request can begin immediately after processing/queue checks. An unknown/incomplete responder set retains the full collection window. One quick ECU reply does not justify ignoring another expected ECU.

ISO-TP assembly and NRC 78 pending replies retain their longer limits: 1-second inactivity and 10-second overall transaction limit. Flow Control block size 8 and requested STmin 10 ms are separate from request scheduling. Physical response/SD processing can add latency; this is not a guaranteed per-PID refresh rate.

Generate request objects with `request` only, such as `{"request":"02 03 00"}`. Old valid `interval_ms` values are accepted for migration but ignored. `response_timeout_ms` may be omitted or set to 70; another value is rejected. Modes 04/05/08 are not configurable polling jobs. Mode 04 remains deliberate button operation.

Optional `round_delay_sec` (0â€“86400 whole seconds, OBD only) waits after a complete enabled-request round is saved before repeating. Omitted or 0 retains continuous polling. During a deliberate wait, scheduled requests/probes pause and OLED shows a countdown without a false link-loss error. See [round delay](docs/obd-round-delay.md) and the 15-request `config.obd.round-delay.example.json` (100 seconds). CAN configuration/capture is unchanged.

Automatic supported polling: use `"requests": []` or omit requests to generate a unique list from confirmed support maps for Modes 01, 02 (frame 00), 06 and 09. The runtime array accommodates up to 992 generated entries; the explicit JSON limit remains 256. Missing/invalid JSON is not a trigger. If no identifiers are confirmed, show NO PIDS and retry discovery after five seconds. Modes 03/07/0A are not automatically added, and Mode 04 stays button-only. See [automatic polling](docs/automatic-supported-polling.md) and `config.obd.auto.example.json`. This does not change CAN mode.

## CAN capture, time and communication loss

CAN mode is listen-only: standard/extended data and remote frames are received without application transmission, acknowledgement or error signalling. A bench transmitter therefore needs another active receiver to acknowledge traffic.

CAN ASC time starts at **0.000000 on the first captured frame**. OBD text time starts at **the first submitted request**, including support discovery. Rotation and communication recovery keep the same origin; a new recording resets it. Pre-request matching OBD traffic is retained as explicitly marked power-on-time records, not fabricated negative timestamps. See [timebase details](docs/first-event-timebase.md).

No CAN traffic shows NO TRAFFIC; confirmed OBD communication loss shows LINK LOST, with ERROR activity, while keeping the selected mode armed. From dev23, five seconds without a measurement reply alone is not a lost-link decision: two missed connection probes or an actual communication-recovery state are required. Recent activity can instead become WAIT briefly while a probe is outstanding. [Observed spare-ECU case and correction](docs/test-reports/2026-12-07-dev23-false-link-lost.md). **Silence never automatically exposes SD.** CAN resumes in the same file when traffic returns. OBD uses bounded connection probes and refreshes discovery after valid contact returns. A stuck transmission or bus-off can require a controller restart; software queues drain first, and `COMM_CAPTURE_GAP` explicitly warns that bus frames may have been missed during that restart. This is not a loss-free recovery claim.

Actual queue drops, receive overruns, SD failures or failure to halt safely are integrity faults. They stop recording and remain visible; they are not hidden by an automatic restart. Select SD deliberately to retrieve files. From dev27, a short press in SD ACCESS opens **Copies done?**, with NO selected. Finish all host copies, tap YES and hold one second. The logger waits for an idle MTP command boundary and no pending upload, closes MTP file/index handles and reboots to the selector with storage hidden. USB briefly reconnects. Tap during USB BUSY cancels the pending exit; no forced idle timeout aborts an upload. A completed CONFIG ERROR/fault also permits tapping back to the SD-only menu. Hardware/storage integrity faults still block another recording until reset. Serial `stop`/`close` and `prepare_update` also deliberately request safe storage access. A duration limit alone does not grant host storage access.

## OLED, USB and firmware updates

SSD1306 128x32: 3.3 V, GND, SDA 18, SCL 19. Normal top badges show mode, activity and alternating firmware / estimated SD usage every two seconds; the bottom line moves with recent communication. A failed OLED does not stop capture. Selection notices also appear over serial; there is no automatic mode start if the OLED fails.

Permanent identity remains `SkiDrive_<hardware number>` across flashes. Prototype hardware is `SKIDRIVE_T41_PROTO_A`. USB commands and exact replies are documented in [firmware-update-usb.md](docs/firmware-package/firmware-update-usb.md). `operating_mode` can now be `sd`, as well as `obd`, `can`, `unknown`. USB update preparation can safely finish from the idle selector without a configuration or CAN traffic. Firmware package authentication and hardware compatibility checks remain required; normal Teensy hardware is not locked hardware.

## Capture and file format

OBD now produces readable `.LOG` text: SkiDrive metadata, `TX-CAN` / `RX-CAN` frame rows, mode/PID descriptions, logical `TX:` / `RX:` payload blocks and status/error lines. This follows the supplied DiagRA reference layout without copying its branding or calendar dates. CAN remains genuine ASC with `//` comments. OBD includes submitted requests/Flow Control and received frames matching its OBD addressing filter, including late, unmatched and malformed responses. Tx means mailbox submission, not verified delivery. Timestamps are software capture/submission times, not exact bus-edge timestamps. See [format and example](docs/obd-readable-log-format.md).

Receive buffering uses a 2048-frame internal-RAM staging queue, a 65536-frame PSRAM queue and a 4096-line PSRAM log queue. An 8192-byte output batch writes at a 4096-byte threshold; long OBD payload lines stream through bounded fragments, reserving the complete line before rotation; partial output is flushed periodically when diagnostics are idle, and on closure. Finite buffers cannot guarantee zero loss during arbitrary bus load or SD stalls. Peak queue usage, overruns, drops, write failures and restart gaps are reported separately. Power-loss backup hardware remains pending.

## Build and validation

Use Teensy 4.1 board package 1.62.0, USB Serial + MTP Disk (Experimental), ArduinoJson 7, Adafruit SSD1306/GFX/BusIO. Open the complete `TeensyOBDSDLogger` sketch in this folder. CAN1 TX22/RX23 and TLE9371VSJ STB grounded externally are unchanged. No CAN FD is added.

Run `./test.ps1` for host regression tests and compilation; it does not flash hardware. See the dated test reports for actual installation evidence. Host tests cannot establish physical button operation, live multi-ECU recovery, high-load loss rates, real SD-full behavior or backup shutdown. Compare parked-vehicle/simulator captures with Kvaser before making those claims. Selected J1979 layout validation is not full J1979-DA compliance or certification; see [review limits](docs/J1979_DA_OCT2011_Review.md).

## OBD addressing selection — dev29

The Windows software must offer **11-bit** and **29-bit** as separate choices. One selected format is used for the entire recording; there is no combined mode or automatic fallback. For 11-bit, generate numeric `address_bits: 11` and tx_id string `7DF`; for 29-bit, generate numeric `address_bits: 29` and tx_id string `18DB33F1`. Keep rx_id string `0` for functional collection. Omitting tx_id selects the corresponding default; mismatching functional IDs or the string both is rejected. Mode 04 retains the existing deliberate two-second button hold on the selected format only. See config.obd.11bit.example.json and config.obd.29bit.example.json. Save the chosen file as `/CONFIG/config_obd.json`, not both examples together as active OBD configurations. The dev27 CONFIG ERROR/button and guarded USB SD exit fixes remain included. The unflashed dev28 combined experiment is superseded; its historical report is retained for traceability.

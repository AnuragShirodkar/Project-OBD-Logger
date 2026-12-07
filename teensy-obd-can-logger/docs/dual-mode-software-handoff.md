# SkiDrive dev24 — Windows software handoff

The firmware has one CAN channel and one selected operating mode. The existing USB protocol remains version 1 and has 18 reply fields. No new flowcharts were generated.

1. Save configurations separately to `/CONFIG/config_obd.json` and `/CONFIG/config_can.json`, using version 2 and matching `operating_mode` obd/can. Preserve the other file and vehicle-specific settings. Each file independently permits at most 32768 UTF-8 bytes; OBD permits up to 256 unique explicit request entries.
2. OBD request objects need `request` only. Do not generate per-job intervals. Legacy valid `interval_ms` values parse but are ignored. Omit `response_timeout_ms` or use 70; other values are rejected. No change to CAN configuration fields or implemented filters is introduced here.
3. Every boot shows CAN/OBD/SD with SD initially framed. Tap cycles available choices; hold 2 seconds confirms. This applies even with one configuration. Missing configurations disable their logging choices. SD needs no configuration or CAN traffic. Do not assume the device is disconnected because it is awaiting selection.
4. During OBD/CAN operation, a tap opens Exit logging? with NO selected. Tap toggles YES/NO; hold two seconds confirms. Recording and OBD round timing continue until YES is confirmed. NO or ten seconds without input dismisses the warning. YES saves/closes first, then opens CAN/OBD/SD selection only after clean closure. This does not expose SD; SD must be deliberately selected. A direct OBD long hold outside the warning/menu remains Mode 04; warning/menu holds cannot trigger it. CLEAR OK lasts two seconds; CLEAR FAIL remains 900 ms. No USB reply fields or JSON settings are added by this UI change.
5. Enumerate `/OBD_LOG/*.LOG` as readable OBD text and `/CAN_LOG/*.ASC` as CAN ASC. Continue accepting legacy OBD .ASC/.TXT recordings. The new OBD format is not ASC; see obd-readable-log-format.md before parsing. Keep supporting older locations without moving/deleting files or flattening colliding basenames. Rotation retains the current recording's time origin. CAN time starts at the first captured frame; OBD at the first submitted request, including discovery.
6. Silence no longer switches to USB storage. Display ERROR/NO TRAFFIC/LINK LOST while keeping the selected mode armed. Communication can recover; controller restarts are explicitly logged as possible capture gaps. Storage/queue-integrity faults still stop capture. Only deliberate SD selection, serial stop/close, or update preparation exposes mounted SD after closure.
7. USB MTP is not necessarily a drive letter. Transfer only while SD is exposed. Bind transfers to the hardware-derived logger ID. Finish transfers and restart before recording again; the button never takes exposed storage away from Windows.
8. Accept `operating_mode: "sd"` in device_info/update_status, alongside obd/can/unknown. Preselection is unknown; confirmed SD is sd. This does not change the permanent ID, product, hardware revision, protocol version or field count. Querying does not stop capture. `prepare_update` can reach ready from the idle selector without loading a config or starting CAN. Enforce the existing ready/fault/counter/signature/hardware gates before bootloader entry.

OBD sequencing uses one active transaction, no extra request gap, and a fixed 70 ms initial-response deadline. Early completion requires all expected responders. Unknown responder sets use the full collection window. ISO-TP/pending handling retains its longer limits. Never present 70 ms as a guaranteed PID refresh period or a deadline that truncates every multi-frame response.

Full USB contract: firmware-package/firmware-update-usb.md. Implementation notes: first-event-timebase.md and sequential-obd-polling.md. Physical mode-button tests, live multi-ECU reconnection, sustained traffic and SD fault tests remain separate from compilation/USB-only verification.

## dev21: optional OBD round delay

Generate top-level `round_delay_sec` only for OBD (whole seconds 0–86400). Missing/0 keeps continuous polling. After one complete enabled-request round is saved, the logger waits this many seconds before repeating. Do not add this key to CAN configs. Suggested UI: **Wait between OBD rounds (seconds)**. The delay is independent of the fixed 70 ms initial-response deadline. See [details and UI help](obd-round-delay.md).

## dev24: automatic supported requests

When the user selects automatic OBD polling, generate `requests: []` or omit requests. Keep the rest of the OBD configuration valid. Do not send null, a string or a new unimplemented flag. A nonempty array continues to select explicit-list polling and the 256-entry validation limit; an empty array is no longer a validation error. CAN remains unchanged and must omit requests.

Suggested UI label: **Automatically request supported identifiers (Modes 01, 02, 06, 09)**. Explain that Mode 02 uses freeze frame 00, other services include monitor/static information, and not every advertised identifier yields a usable value. No automatic 03/07/0A jobs or Mode 04 are added.

The logger generates its list in RAM, up to the 992-entry structural bound, without rewriting the SD config. round_delay_sec still applies after each saved round. A no-evidence scan shows NO PIDS and retries after five seconds. USB protocol/field count and hardware identity do not change. See automatic-supported-polling.md for partial-map/inventory limits and validation boundaries. This configuration requires dev24 or later.

## dev25: readable OBD export

OBD .LOG contains TX-CAN/RX-CAN rows, hexadecimal CAN IDs/data, decimal elapsed milliseconds, mode/PID descriptions and complete logical TX/RX payload lines. A payload may exceed 12 KiB of text; do not impose the 320-byte firmware queue-chunk size as a line limit. Chunks are joined without extra newlines. Raw frames and assembled payloads are two views of the same exchange, not two independent measurements. Preserve negative, invalid, late/unmatched and timeout information. Device/firmware metadata stays SkiDrive; no calendar date or external vendor/driver details are copied. The extension change does not change JSON, USB commands or update-package format.

## dev26: responder-aware support discovery

No JSON or USB schema change. Each service's base support-map request and its retry retain the full 70 ms collection window so a new responder can be discovered. For later ranges, the preceding support bitmap selects expected ECU IDs. A single expected ECU permits immediate completion after its valid terminal reply; multiple expected ECUs must all complete, or the initial window expires. Incomplete evidence or inventory overflow retains full collection. Existing pending/multi-frame limits and serialized next-request queue checks remain unchanged. Normal post-discovery polling already had expected-responder completion. This change removes the unconditional discovery wait for eligible continuation-map requests; it does not guarantee every request takes less than 70 ms.

## dev27: SD exit and fault navigation

After CONFIG ERROR/final fault closure, tapping opens a menu where SD remains available. SD ACCESS no longer requires a physical power cycle: finish copies, tap to open Copies done? (NO default), tap YES, hold two seconds. USB BUSY waits for the MTP command boundary/quiet guard and no pending upload; a tap cancels. The device closes MTP file/index handles and performs a controlled reset to the hidden-storage selector. Expect COM/MTP removal and rediscovery with the same hardware ID. Do not continue transfers across this restart. Firmware-update preparation cancels any pending SD exit. The idle timer does not prove that the Windows copy queue is complete, so the explicit user confirmation is required.

## dev28: combined OBD addressing

Add an addressing choice **11-bit / 29-bit / Both**. For Both, generate string `"address_bits":"both"`, omit tx_id, and omit rx_id or use string `"0"`. Do not generate numeric 40, an array, two config files or a single-format tx_id alongside Both; they are rejected. See config.obd.dual.example.json. No USB reply fields or protocol versions change. The log header says 11 and 29 and lists both functional IDs; raw rows preserve Std/Ext. IDs are not interchangeable and responses must remain associated with their request/address format.

Support discovery runs separately for both formats; the inventory can contain eight observed responders each. Automatic/configured jobs carry per-format eligibility, with up to two serialized transactions per identifier. Round delay applies after both formats have been attempted. Show Mode 04 as unavailable in combined mode; firmware rejects the clear-button hold and displays CLEAR OFF. Existing single-format JSON remains valid and is not automatically converted. Mode selection still selects OBD/CAN/SD, not addressing format; addressing comes from the chosen OBD JSON.

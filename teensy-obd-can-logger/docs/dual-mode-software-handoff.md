# SkiDrive dev20 — Windows software handoff

The firmware has one CAN channel and one selected operating mode. The existing USB protocol remains version 1 and has 18 reply fields. No new flowcharts were generated.

1. Save configurations separately to `/CONFIG/config_obd.json` and `/CONFIG/config_can.json`, using version 2 and matching `operating_mode` obd/can. Preserve the other file and vehicle-specific settings. Each file independently permits at most 32768 UTF-8 bytes; OBD permits up to 256 unique request entries.
2. OBD request objects need `request` only. Do not generate per-job intervals. Legacy valid `interval_ms` values parse but are ignored. Omit `response_timeout_ms` or use 70; other values are rejected. No change to CAN configuration fields or implemented filters is introduced here.
3. Every boot shows CAN/OBD/SD with SD initially framed. Tap cycles available choices; hold 2 seconds confirms. This applies even with one configuration. Missing configurations disable their logging choices. SD needs no configuration or CAN traffic. Do not assume the device is disconnected because it is awaiting selection.
4. During recording, tap opens the menu without stopping capture. Confirming another mode safely closes the current recording before switching. Confirming SD safely closes it before USB file access. A direct OBD long hold outside the menu remains Mode 04; selection holds cannot trigger it.
5. Enumerate new ASC recordings under `/OBD_LOG` and `/CAN_LOG`. Keep supporting older locations without moving/deleting files or flattening colliding basenames. Rotation retains the current recording's time origin. CAN time starts at the first captured frame; OBD at the first submitted request, including discovery.
6. Silence no longer switches to USB storage. Display ERROR/NO TRAFFIC/LINK LOST while keeping the selected mode armed. Communication can recover; controller restarts are explicitly logged as possible capture gaps. Storage/queue-integrity faults still stop capture. Only deliberate SD selection, serial stop/close, or update preparation exposes mounted SD after closure.
7. USB MTP is not necessarily a drive letter. Transfer only while SD is exposed. Bind transfers to the hardware-derived logger ID. Finish transfers and restart before recording again; the button never takes exposed storage away from Windows.
8. Accept `operating_mode: "sd"` in device_info/update_status, alongside obd/can/unknown. Preselection is unknown; confirmed SD is sd. This does not change the permanent ID, product, hardware revision, protocol version or field count. Querying does not stop capture. `prepare_update` can reach ready from the idle selector without loading a config or starting CAN. Enforce the existing ready/fault/counter/signature/hardware gates before bootloader entry.

OBD sequencing uses one active transaction, no extra request gap, and a fixed 70 ms initial-response deadline. Early completion requires all expected responders. Unknown responder sets use the full collection window. ISO-TP/pending handling retains its longer limits. Never present 70 ms as a guaranteed PID refresh period or a deadline that truncates every multi-frame response.

Full USB contract: firmware-package/firmware-update-usb.md. Implementation notes: first-event-timebase.md and sequential-obd-polling.md. Physical mode-button tests, live multi-ECU reconnection, sustained traffic and SD fault tests remain separate from compilation/USB-only verification.

## dev21: optional OBD round delay

Generate top-level `round_delay_sec` only for OBD (whole seconds 0–86400). Missing/0 keeps continuous polling. After one complete enabled-request round is saved, the logger waits this many seconds before repeating. Do not add this key to CAN configs. Suggested UI: **Wait between OBD rounds (seconds)**. The delay is independent of the fixed 70 ms initial-response deadline. See [details and UI help](obd-round-delay.md).

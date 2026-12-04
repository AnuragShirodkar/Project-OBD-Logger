# SkiDrive USB firmware-update protocol 1

Reference firmware **1.2.0-dev13** (USB-only preparation bench-verified). The production formatter is
`UsbUpdateProtocol.h`; `pollStop()` handles commands and `updateStatus()` builds
the snapshot. This application interface reports identity and safely closes
logging; the separate bootloader installs firmware.

## Connection and exact wire format

### Device-ID rename in dev11

Starting with `1.2.0-dev11`, the public `id` is `SkiDrive_<numeric serial>`.
Previous firmware returned `OBD_<numeric serial>`. The fuse-derived number is
unchanged: `OBD_1757338` becomes `SkiDrive_1757338`. Future updates must keep
the full new ID. Historical logs are not rewritten. Log filenames still use
`01_OBD_1757338.TXT` / `01_CAN_1757338.ASC` to identify their recording mode.

Update the Windows app's discovery/parser and saved device records to accept
the case-sensitive `SkiDrive_` prefix. During this specific old-to-dev11 update,
allow the documented prefix migration only when the exact numeric serial,
approved hardware revision and expected target firmware all match. Do not treat
arbitrary changed IDs as success. Keep support for old `OBD_` IDs when finding
devices that have not yet been upgraded. The supplied schema accepts both.

The legacy `device_type: "OBD_LOGGER"` is a compatibility token, not the displayed
device name; it and the package manifest type remain unchanged. Display `id`
directly rather than constructing an `OBD_` name in the app. Firmware version
is a separate field used for support and verification. `dev11` identifies a
development build, not a certified production release; the long task suffix
from dev10 is no longer used.

Application VID **16C0**, PID **04D5**, serial interface MI_00. Discover the COM
port: COM8 is only a bench assignment. Windows name: **SkiDrive_1757338**;
API ID: **SkiDrive_1757338**. Open at **115200**, DTR asserted, and keep
reading. This is USB line coding, not the CAN bitrate.

Send lowercase ASCII commands without leading/trailing spaces, followed by LF:

- `device_info\n`: current identity and logging/update status.
- `update_status\n`: **identical fields and format** to device_info.
- `prepare_update\n`: request stop, invoke normal stopRun when eligible, return
  the same status object. It does not reboot/program. Poll until ready or failed.
- `stop\n` or `close\n`: ordinary stop request, without a direct @UPDATE reply.

CR and CRLF also terminate commands. Maximum length is31 characters; overlong
lines are discarded through a terminator. Unknown commands receive no reply.

Each reply is exactly **`@UPDATE ` + JSON object + LF**. The prefix is8 bytes.
There is no length prefix, checksum, command tag or request ID. Ignore other
console lines. Reads can split/combine lines, so retain partial bytes until LF.
Use one outstanding query per port and parse JSON by property name, not order.
Keep a bounded line buffer (for example4096 bytes), discard oversized lines
through LF, then retry. Replies can be dropped by the best-effort console queue
under load. Ignore unknown future JSON properties.

## Exact generated reply examples

These illustrate formatter output; they are not all measured bench states.
[examples/usb-update-replies.jsonl](examples/usb-update-replies.jsonl) is generated
by calling the production formatter for all four states. Strip the prefix before
using [usb-update-reply.schema.json](usb-update-reply.schema.json).

Response to `device_info\n` before preparation:

```text
@UPDATE {"protocol":1,"product":"SkiDrive","display_name":"SkiDrive OBD/CAN Logger","device_type":"OBD_LOGGER","id":"SkiDrive_1757338","firmware":"1.2.0-dev13","hardware":"SKIDRIVE_T41_PROTO_A","operating_mode":"can","state":"not_prepared","sd_mounted":true,"oled_ready":true,"logging_fault":false,"sd_failures":0,"log_drops":0,"capture_drops":0,"can_esr1":0,"stop_reason":"none","flash_enabled":false}
```

Response to `update_status\n` after successful preparation:

```text
@UPDATE {"protocol":1,"product":"SkiDrive","display_name":"SkiDrive OBD/CAN Logger","device_type":"OBD_LOGGER","id":"SkiDrive_1757338","firmware":"1.2.0-dev13","hardware":"SKIDRIVE_T41_PROTO_A","operating_mode":"can","state":"ready","sd_mounted":true,"oled_ready":true,"logging_fault":false,"sd_failures":0,"log_drops":0,"capture_drops":0,"can_esr1":0,"stop_reason":"Firmware update preparation","flash_enabled":false}
```

## All reply fields

- **protocol**: integer1; reject unsupported installation protocols.
- **product**: string `SkiDrive`, the product-family compatibility value.
- **display_name**: string `SkiDrive OBD/CAN Logger`, a UI label.
- **device_type**: string `OBD_LOGGER` retained for compatibility; this legacy
  token covers the dual-mode product. Use operating_mode for the selected mode.
- **id**: stable fuse-derived string such as `SkiDrive_1757338`, numeric serial unchanged by updates; see the dev11 prefix migration above.
  This is not cryptographic authentication or a guarantee of collision freedom.
- **firmware**: exact compiled version. Match the manifest exactly after reboot;
  use a real version parser, not string ordering, for downgrade policy.
- **hardware**: `SKIDRIVE_T41_PROTO_A`, the user-assigned current prototype revision,
  defined centrally in ProductIdentity.h. It is independent of device ID, firmware
  version, SD and JSON; it is not an autodetected PCB silkscreen. Future production
  PCBs need their own revision. Older `unassigned` devices remain blocked.
- **operating_mode**: `obd`, `can`, `sd` or `unknown` before a logging configuration or SD access is selected. From dev20 every boot waits at the CAN/OBD/SD selector. SD access and update preparation from this idle selector need no CAN connection or valid configuration.
- **state**: `not_prepared`, `preparing`, `ready` or `failed`, as defined below.
- **sd_mounted**: boolean startup mount result, not a live presence check or proof
  that a log was saved.
- **oled_ready**: boolean communication/initialization result, not physical visual
  verification. OLED failure alone does not stop logging or clean shutdown.
- **logging_fault**: boolean recorded acquisition/logging fault.
- **sd_failures**: unsigned32-bit integer, SD failure count.
- **log_drops**: unsigned32-bit integer, lost text-queue entries.
- **capture_drops**: unsigned32-bit integer, failed receive-staging inserts.
- **can_esr1**: unsigned32-bit **decimal JSON integer**, raw CAN1 ESR1, or0 before
  CAN starts. It includes normal state bits; nonzero alone is not a failure.
- **stop_reason**: diagnostic string, initially `none`; not a stable error-code
  enum. Quotes/backslashes/control characters are JSON-escaped by the formatter.
- **flash_enabled**: boolean, always `false`: no application flash-write API.
  The separate core bootloader can still be used after validation/readiness.
  Do not wait for this field to become true or use it to bypass other checks.

All counters are integers0..4294967295. Snapshots can change while recording.
No private key, source code or SD content is returned. Provisioning records must
still establish normal versus locked hardware; the ID does not establish that.

## State semantics and normal installation gate

- **not_prepared**: recording/discovery/startup or otherwise not finished closing.
  Identity/status queries do not stop the run.
- **preparing**: closing/draining in progress. Do not program yet.
- **ready**: finished with completedClean=true; queues processed, pending log text
  and applicable footer written, file flushed/checked and closed. A clean idle or
  timed stop can also yield ready without prepare_update.
- **failed**: finished without clean closure, including invalid config, storage
  trouble or a recorded acquisition/CAN fault. Abort normal installation.

Ready does not authenticate a package. Before bootloader entry require a trusted
signed release, signature/hash/HEX validation, product/type/protocol match, exact
membership of hardware in target.hardware_revisions, selected ID, reliable USB
power, CAN disconnection and completed host MTP transfers. Never whitelist
`unassigned` or wildcard revisions just to pass the compatibility check.

The prototype profile identifies the known normal Teensy4.1 development assembly
with external PSRAM, CAN1 TX22/RX23, TLE9371VSJ and SSD1306. It is not approval for
an unknown PCB or locked board. Old firmware must be explicitly provisioned and
queried before the app can rely on the new assigned hardware field.

## Bootloader, programming and verification

After normal checks and ready, finish MTP transfers, set the selected COM port's
line coding to **134 baud**, close it, and wait for HalfKay VID16C0/PID0478.
The core handles this; pollStop does not. Require exactly one Teensy/bootloader
connected for this initial updater because the CLI can select the first one found.
Do not use broad soft-reset discovery to guess among multiple units.

Launch the separate approved CLI hidden with `--mcu=TEENSY41 -v` and the verified
fixed-path HEX. Capture output/exit code and use a finite timeout. After reboot,
rediscover and require same ID, intended firmware and approved hardware. COM
listing can briefly be stale; retry opening within the return deadline. Loader
exit0 or USB appearance alone is not success. This is a normal-board HEX path,
not an approved EHEX/Lockable Teensy installer.

Suggested app deadlines:3 s/query, up to2 retries;30 s total preparation;15 s
bootloader appearance;120 s programming;30 s application return. These are app
defaults to bench-test, not OBD response timings. Do not automatically retry an
uncertain flash. Interrupted programming does not guarantee old firmware survives.

Normal preparation failure must not silently enter recovery. Program-button/core
recovery is a separate internal/service route with trusted image and explicit
device/provisioning checks. Before dev13, USB-only OBD pending TX caused normal readiness to fail. Dev13
records unconfirmed communication separately, proves CAN freeze, drains queues
and closes the log before ready, without an ECU or a config-mode change. Real
SD/capture/logging failures and CAN-stop timeout still fail; counters are not
cleared. Older firmware needs the separately controlled initial service upgrade.

This interface adds no dual-image rollback, in-app installer, source encryption or
hardware-enforced signature rejection. Normal Teensy is still reprogrammable
outside the official app. Signing protects the app's package acceptance path.

# Hardware compatibility identity

On 30 November 2026 the project owner assigned **SKIDRIVE_T41_PROTO_A** to the
existing normal Teensy4.1 prototype assembly. It is implemented centrally as
`SKIDRIVE_HARDWARE_REVISION` in ProductIdentity.h and reported by all three USB
update commands from firmware `1.2.0-dev10-usb-handoff`.

It describes the existing development assembly (normal Teensy4.1, external PSRAM,
CAN1 TX22/RX23/TLE9371VSJ, SSD1306 and GPIO40 Mode04 control). It is not a fabricated
production-PCB revision. New PCB wiring/security variants must get separately
approved compatibility identities and package target lists.

The value is a firmware-declared target profile, not hardware autodetection or
authentication. A build reporting it does not prove an unknown physical unit has
that wiring, RAM or security state. Keep a provisioning record linking the actual
unit's permanent ID and board/security type to its approved hardware revision.

For this prototype, the release manifest target is:

```json
{
  "board": "teensy41-standard",
  "mcu": "IMXRT1062",
  "hardware_revisions": ["SKIDRIVE_T41_PROTO_A"],
  "usb_update_protocol": 1
}
```

This target fragment is not a signed release package. Production signing/trust
provisioning and release/bench approval remain required. Keep the value unchanged
across software-only updates to this same hardware; it is separate from firmware
version and the fuse-derived numeric serial `1757338`. Dev11 renames this unit's
public ID from `OBD_1757338` to `SkiDrive_1757338`; the number remains unchanged.

Firmware through dev9 reported `unassigned`. Do not add that value to an approved
release to make a normal install pass. A known older prototype needs a separate
trusted internal provisioning/recovery install, followed by a device_info readback.
The blocked integration template intentionally continues using unassigned.

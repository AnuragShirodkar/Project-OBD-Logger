# SkiDrive SD layout — dev19

Store configurations at these exact paths (Windows may hide `.json` extensions):

```
/CONFIG/config_obd.json
/CONFIG/config_can.json
/OBD_LOG/01_OBD_<serial>.ASC
/CAN_LOG/01_CAN_<serial>.ASC
```

Firmware creates CONFIG, OBD_LOG and CAN_LOG. A regular file occupying one of
those directory names is an error; it is never overwritten. Log files use the
next unused sequence for that mode, never overwrite recordings, and rotate
before exceeding 250,000,000 bytes including the header/footer.

## Which configuration starts?

- Both named files present: OLED offers OBD/CAN, initially OBD. Short press pin 40
  to move the frame; hold for two seconds to confirm. There is no idle timeout.
  The selected file is then validated. The confirmation hold/release cannot also
  clear faults or switch modes once operation begins.
- Only config_obd.json: validate and start OBD automatically.
- Only config_can.json: validate and start CAN automatically.
- Selected file invalid, oversized, a directory, or mode/filename mismatch:
  CONFIG ERROR, no CAN start, expose mounted SD for correction. No automatic
  substitution of the other file, no default PID polling.
- Neither named file: retain legacy precedence CONFIG/config.json then root
  config.json. A present invalid preferred legacy config blocks fallback.
- Named-file precedence is based on presence, not successful parsing. For example,
  two files with one invalid still show the selector; choosing the invalid one
  shows CONFIG ERROR. This avoids silently selecting a different operating mode.

Examples in the active project root are named config_obd.json and config_can.json.
Use a version-2 object with operating_mode matching the filename. A version-1 OBD
file is still parseable, but new software should generate version 2.

## During a recording

A short release requests the other mode if its named file exists. The logger stops
scheduling, finishes the active exchange, halts CAN, drains queues and closes the
old ASC file. Only successful integrity/closure checks permit loading the new
config. The OLED shows SWITCHING during closure. A missing destination leaves the
old run active; an invalid destination produces CONFIG ERROR after safe closure.

The two-second OBD hold sends Mode 04 as before. A long hold does not also produce
a short-release event. No Mode 04 is sent in CAN mode or on the selection screen.

No USB SD exposure occurs between a successful mode switch's two runs. Explicit
stop, duration/no-traffic stop, update preparation or faults expose mounted SD
only after closure. Once exposed, the button does not take storage away from the
host: finish transfers and restart to record again. This is necessary to avoid
opening a file while Windows may still be modifying it.

## Migration and ASC content

Old LOGS/root recordings and legacy config files are retained. Software should
read both new mode folders and old locations, without flattening colliding paths.
No firmware code moves or deletes existing files.

Both new logs are ASC text, not merely renamed TXT. Metadata and diagnostic
explanations start with //; actual CAN frame rows contain elapsed seconds,
channel, ID, direction, d/r, DLC and data. OBD includes outgoing request/Flow Control
submissions and matching received frames; CAN is receive-only and passive. Each
segment has Begin Triggerblock and End Triggerblock on clean closure. There is no
invented calendar date. Diagnostic comments retain their stated power-on-ms time
base; frame rows use run elapsed seconds. Tx is mailbox submission time, not
proof of physical completion or a positive ECU answer.

Restart after file transfers to discover added/removed configuration files.
Changing an exposed config file does not begin capture automatically.

# Dev11 public device-ID rename

Date: 2026-11-30. User confirmed USB-only and CAN disconnected before upload.

Installed firmware `1.2.0-dev11` on numeric serial `1757338`. The user requested
that the public ID use SkiDrive branding, removing the old OBD prefix. Readback
after reboot showed `id: SkiDrive_1757338`, `firmware: 1.2.0-dev11`, and
`hardware: SKIDRIVE_T41_PROTO_A`. Both device_info and update_status returned
the new identity. The underlying fuse-derived number was not changed.

HEX SHA-256:
`28c4a4aa41fe2786e912caacdb90410009d34aa20b46ca78a572dcc5b72c4185`.

The previous dev10 firmware was in OBD mode and reported failed with
`TX pending at transaction end; stopped without resetting RX`. Its SD failures,
log drops and capture drops were zero. Before the internal recovery upload, its
latest SD log was copied and verified to contain the dev10 firmware header and
CAPTURE_DRAINED. This was a separate internal recovery operation, not a successful
normal prepare_update check. The hidden CLI upload then exited zero.

The existing SD config was preserved. With CAN still disconnected, dev11 also
stopped for the same no-ACK/pending-TX reason; the rename does not cure that bench
condition. Final update_status reported failed, logging_fault true, SD mounted,
OLED ready and zero SD failures/log drops/capture drops. No normal readiness or
live traffic validation is claimed by this test.

The new closed SD log was read back through MTP. Its first lines were:

```text
SkiDrive OBD/CAN Logger
Firmware: 1.2.0-dev11
Logger: SkiDrive_1757338
File: /LOGS/13_OBD_1757338.TXT
```

CAPTURE_DRAINED was present. Filenames retain their recording-mode prefix and
numeric serial, so existing files are preserved and numbering continues.

Full host tests and Teensy Serial+MTP compilation passed. Added tests cover the
maximum 24-bit serial without truncation, malformed IDs, bounded identity output
and unchanged OBD/CAN log filenames with the new ID. Windows app migration must
follow the current USB contract: accept old and new prefixes, but permit a changed
ID during this upgrade only when numeric serial, hardware and target version match.

`dev11` remains a development build designation; no production release or
certification claim is added by shortening the version string.

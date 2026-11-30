# Real dev12 firmware package for the Windows app bench test

Use [SkiDrive_1.2.0-dev12_BENCH_TEST.skfw](SkiDrive_1.2.0-dev12_BENCH_TEST.skfw)
in the app. It contains the real compiled normal-Teensy 4.1 firmware, not the
four-byte integration template. The prototype hardware target is
`SKIDRIVE_T41_PROTO_A`. The package follows the existing signed `release` container
format, but is a **development candidate signed with a test-only key**, not a
customer/production release. Actual app installation and OLED inspection are pending.

## Software team: provision the test key first

The [software-team confirmation](software-team-confirmation.txt) includes both
live USB replies from 30 November 2026, key fingerprint, unit/profile records,
readiness setup and service recovery instructions. The live OBD/USB-only snapshot
was failed, not ready. Send the fingerprint and provisioning confirmation through
the company's trusted channel; this document is not independent authentication.

In the test app's independently maintained trusted-key list, add:

- Algorithm: Ed25519.
- Key ID: `skidrive-bench-20261130`.
- Public key: [test-signing-public-key.bin](test-signing-public-key.bin), exactly
  32 raw bytes. [test-key-info.json](test-key-info.json) also provides hex, base64
  and SHA-256 for integration and comparison.

Do not add this key to a customer/production app. Do not automatically trust a key
from the package or disable signature checks. The private key is retained only
in the local ignored build/bench-signing directory; it is not in Git, the package
or the handoff ZIP. Clean build operations can remove that test key. Do not use
it for production signing.

The package has only manifest.json, firmware.hex, release-notes.txt and the raw
64-byte signature.ed25519. The public key is supplied separately for deliberate
test-app provisioning. Expanded manifest and notes beside the package are copies
for inspection; verification uses the exact bytes inside the package.

## Install test

1. Prepare USB-only hardware, disconnect CAN and finish all SD/MTP transfers.
2. Use a valid CAN-mode bench config and restart before testing. With no traffic,
   CAN mode closes cleanly after three seconds and permits SD access. Keep a copy
   of the original OBD config and restore it after the update test. This task has
   not changed the device's SD config or flashed dev12 directly.
3. Refresh Scan and select `SkiDrive_1757338`; current expected firmware is dev11.
4. Import this .skfw, verify the signature/target/version, and install only after
   normal prepare_update reports ready. A failed preparation must abort. In OBD
   mode without an ECU, the pending-TX fault is expected and is not readiness.
5. After reboot require the same `SkiDrive_1757338`, approved hardware and exact
   firmware `1.2.0-dev12`. Loader exit zero alone is not success.
6. Check the top-right OLED badge: `V1.2.0` for two seconds, then SD usage for two
   seconds, repeating. The full dev12 string is in USB replies and the log header.

If the device is unresponsive or cannot close its current log safely, use the
separate service/recovery procedure. Do not make the normal app silently bypass
failed preparation. The test setup does not add rollback or power-loss immunity.

## Checks completed before sharing

Full host tests and Teensy compilation passed. Package signature, manifest schema,
Intel HEX checksums/ranges, exact size/hash and embedded build version checked.
Unknown-key and modified-image rejection checked. [verification.json](verification.json)
records source revision and hashes. These are offline checks, not a completed
Windows-app installation or live CAN/OLED hardware validation.

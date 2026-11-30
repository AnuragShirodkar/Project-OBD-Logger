# Dev14 version-only updater test

Select **SkiDrive_1.2.0-dev14_BENCH_TEST.skfw** in the test app to test an upgrade
from installed dev13. This task did not flash or change the connected logger.

Only the firmware version changed: `1.2.0-dev13` to `1.2.0-dev14`. The decoded
program image has the same address layout and differs by exactly one byte:
ASCII `3` to `4` at `0x6002cb76`. No functionality, SD config, CAN behaviour,
device ID, hardware profile or OLED layout was changed. The compact OLED badge
still shows `V1.2.0`; the exact version is reported over USB and in new log headers.

The package uses the same test-only Ed25519 key, `skidrive-bench-20261130`, and
the same public key as dev13. A test app already provisioned with that key needs
no new key. Do not add this key to production. The private key is not supplied.

Target: known normal Teensy 4.1 / IMXRT1062, `SKIDRIVE_T41_PROTO_A`, USB protocol 1.
Keep CAN disconnected, use stable USB power, finish MTP transfers, authenticate
the package and require normal `prepare_update` readiness before programming.
After restart require the same selected SkiDrive ID/profile and exact version
**1.2.0-dev14**. Do not accept uploader exit zero alone as success.

Compilation, USB formatter tests, image comparison, signature/schema/hash checks,
unknown-key rejection and altered-firmware rejection passed. See verification.json
for hashes and source revision. Installation through the Windows app and its
post-restart verification remain pending. This is a bench candidate, not a
production/customer release. The existing update acceptance rules still apply.

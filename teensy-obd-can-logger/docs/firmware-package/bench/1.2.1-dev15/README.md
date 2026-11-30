# V1.2.1 OLED version test

Select **SkiDrive_1.2.1-dev15_BENCH_TEST.skfw** in the test app. It is the next
candidate after dev14; this task did not flash or change the connected logger.

After the app installs it:

- OLED firmware badge: **V1.2.1**.
- Exact USB/app and new log-header version: **1.2.1-dev15**.
- The same badge still alternates with SD usage every two seconds.

Only the full and compact version text changed. Program-data comparison against
dev14 found exactly three changed bytes: the patch digit in the OLED string,
the patch digit in the full version, and dev14's final digit becoming dev15.
All other programmed bytes, address layout, behaviour and UI layout are unchanged.
The device ID, hardware revision, CAN behaviour, USB-only preparation and SD
configuration/data are not changed by this build.

The same test-only Ed25519 key `skidrive-bench-20261130` is used. A test app that
already trusts its public key needs no new key. Do not provision it in production.
The target remains known normal Teensy 4.1 / IMXRT1062, SKIDRIVE_T41_PROTO_A,
USB update protocol 1. Keep normal signature, compatibility and ready-state checks.

Use stable USB-only power, disconnect CAN, finish MTP transfers, and prepare the
logger before installing. After restart require the same selected SkiDrive ID,
compatible hardware, and exact version **1.2.1-dev15**. Check the OLED badge as
a separate visual check; loader exit zero alone does not confirm update success.

Compilation, version-only image comparison, manifest schema, signature/hash,
unknown-key rejection and modified-image rejection passed. See verification.json
for the source revision and hashes. Windows-app installation and OLED visual
confirmation are pending. This is a development bench package, not a production release.

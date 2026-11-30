# Dev13 USB-only update bench package

Use [SkiDrive_1.2.0-dev13_BENCH_TEST.skfw](SkiDrive_1.2.0-dev13_BENCH_TEST.skfw).
It contains the real compiled normal-Teensy 4.1 firmware, signed with the same
test-only key as dev12. It is not a production release. The legacy package
device_type remains OBD_LOGGER; the actual API ID is SkiDrive_1757338.

## Software team

Test key ID: `skidrive-bench-20261130`, algorithm Ed25519. The supplied
[public key](test-signing-public-key.bin) is 32 raw bytes; its SHA-256 is
`202dbe4c41cc66f89111ab6e12ef914e598e0177152ea6308a2402576302cb61`.
Use [test-key-info.json](test-key-info.json) for the hex/base64 representation.
Confirm the fingerprint and known prototype assignment through the trusted team
channel. Provision this key only in a test app, never a production trust store.
The private key is not supplied or committed.

Target: standard normal Teensy 4.1 / IMXRT1062, SKIDRIVE_T41_PROTO_A, USB update
protocol 1. Do not apply this profile to a different production PCB or locked unit.

## USB-only preparation

Keep CAN disconnected, use stable USB power, and finish all MTP transfers. No
vehicle, ECU or temporary CAN-mode config is needed after dev13 is installed.
The existing valid OBD config can remain. Query identity, send prepare_update and
poll update_status. Require ready, logging_fault false, matching hardware/ID and
the existing recording-integrity checks. Signature and safe-stop checks stay on.
Do not require can_esr1 to equal zero; it is a raw register, not an SD-fault flag.

Dev13 stops unconfirmed OBD communication, verifies CAN freeze, drains software
queues and closes the log safely. SD write failures, dropped data, invalid config
or a CAN-stop timeout still block normal preparation. They are not cleared to
force readiness. The response format remains the same 18-field protocol.

Dev11/dev12 cannot use this fix until upgraded. The known prototype received a
one-time controlled service installation after its old closed log was checked.
For another older unit already failed, use the separately controlled service
procedure; do not let the normal app silently bypass failed preparation.

## Actual result / next app test

Current full wire replies are in [device_info.txt](device_info.txt) and
[update_status.txt](update_status.txt). [software-team-confirmation.txt](software-team-confirmation.txt)
collects the key/profile confirmation and readiness result. Keep the documented
bounded USB query retries: a single handoff-capture query timed out; subsequent
queries returned ready on attempts 2 and 3 (approximately 3.1 and 6.1 seconds).
Do not assume an immediate response or skip a missing-readiness check.

SkiDrive_1757338 is already running dev13. Device_info, prepare_update,
update_status and repeated prepare_update all returned ready in OBD mode with
CAN disconnected. SD failures and capture/log drops were zero. Its SD log was
read back and contained CAN_STOPPED and CAPTURE_DRAINED. No SD config was changed.

The app may correctly display "already up to date" for this package on this unit.
Only an explicitly allowed bench reinstall should install the same version;
otherwise use a later candidate for the next upgrade test. Do not install older
dev12 just to force a version change: that restores the old USB-only limitation.
An end-to-end signed Windows-app installation is still a separate uncompleted test.

After any actual app upload, require the same ID/profile and exact firmware
1.2.0-dev13. An uploader exit zero alone is not success. Recovery remains a separate
operator-controlled normal-board procedure using the physical Program button,
authenticated compatible image and post-restart checks. No automatic rollback
or guarantee of old firmware survival is provided.

See [verification.json](verification.json), the expanded [manifest](manifest.json)
and [release notes](release-notes.txt). The package uses the existing signed
release container format but is a development candidate, not customer approval.

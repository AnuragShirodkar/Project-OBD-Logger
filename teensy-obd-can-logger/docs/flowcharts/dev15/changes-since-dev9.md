# Changes from the dev9 atlas

The original 33-page atlas already covered both OBD and passive Classical CAN.
This new 41-page atlas updates the source snapshot to 1.2.1-dev15 and retains
that coverage. It does not change product firmware.

## Refreshed existing pages

- 01: current source/build status and firmware versus external-app boundaries.
- 02: SkiDrive API prefix, assigned hardware profile and full/compact versions.
- 07: CAN-stop polling in the exact main-loop order and additional final-close gate.
- 09: clearer staged-frame repeat arrow label; receive-buffer behaviour unchanged.
- 11: unconfirmed TX stops communication safely; it is not automatically an SD fault.
- 23: new/legacy numeric-ID parsing without changing existing OBD/CAN filenames.
- 24: FRZ/HALT stop request, acknowledgement/timeout, full integrity and flush gates.
- 25: bounded escaped USB replies, assigned profile and explicit update request.
- 26: UPDATE READY status and preserved fault/configuration precedence.
- 27: two-second firmware/SD badge phase and V1.2.1 versus exact dev15 version.
- 32: real recording faults retained; CAN-stop timeout/final-flush failures added.
- 33: inactive helpers remain explicitly inactive in the current snapshot.

## Added pages

34. Identity/profile/version details and maximum-serial buffer handling.
35. CAN-stop guard state machine and clean-recording gates.
36. Bounded 18-field reply formatting and diagnostic-text escaping.
37. Nonblocking two-second OLED firmware/SD alternation.
38. External signed .skfw acceptance and rejection gates.
39. External app plus firmware USB-only preparation/install/verification contract.
40. Separate operator-controlled service recovery and trust boundary.
41. External bench-release lifecycle and version-only test evidence.

The runtime delta is confined to four existing source modules and two added
headers: ProductIdentity.h, StoragePaths.h, usb_identity.c,
TeensyOBDSDLogger.ino, UpdatePreparation.h and UsbUpdateProtocol.h. Other runtime
module hashes are checked against the reviewed dev9 baseline before their charts
are inherited. External package/app/service pages are not proof of actual Windows
app behaviour, in-device signature enforcement or automatic rollback.

# dev24 automatic supported polling validation — 2026-12-07

## Approved scope and behaviour

The user chose automatic supported-identifier polling for Modes 01/02/06/09 when an otherwise valid OBD config has no request entries. Missing requests and an empty array activate it. Nonempty lists retain the explicit filtering policy; malformed/null request fields, malformed JSON or a missing config remain errors. CAN is unchanged. No automatic 03/07/0A jobs or Mode 04 are added. Mode 02 uses freeze frame 00.

Generation happens after the existing discovery scan. It unions positive support evidence across observed ECUs, removes duplicate mode/identifier pairs and excludes repeated support-range queries (already recorded during discovery). Unknown or malformed maps do not create measurement jobs. Existing response/deadline/ISO-TP, logging, round delay, button warning, Mode 04 and USB ownership behaviour remain. No evidence of supported identifiers shows NO PIDS and retries discovery five seconds after scan completion, with no guessed measurement requests or automatic SD exposure.

Each JSON remains limited to 32768 bytes; explicit lists remain limited to 256 entries. The bounded runtime array now holds 992 generated jobs (248 non-map identifiers per service, four services). Generation preflights capacity and fails without partial output/truncation. ECU inventory remains eight; overflow logs an incomplete-inventory warning and known positive evidence can still be polled. This is not a promise of 992 supported PIDs, a complete vehicle inventory or decoded values for every identifier.

An example configuration is config.obd.auto.example.json. It has requests [] and a 100-second delay after each saved round. The software handoff and active README/SD layout were updated. Old OBD-only firmware, SD files and flowcharts were not edited by this task. Unrelated user changes were preserved. Dev24 also contains the previously built dev23 correction for false LINK LOST; that earlier correction was not separately installed.

## Checks performed

- Full test.ps1 succeeded: 25 host executables including the layout reporter, followed by Teensy 4.1 Serial+MTP compilation.
- Automatic tests covered all four services, missing/empty selection, union across ECUs, duplicate support, disabled support-query identifiers, Mode 02 frame byte, no evidence, inventory overflow, highest support range, all 992 generated entries, insufficient capacity without partial writes, two full scheduling cycles, round-delay expiry and clearing stale list counts on rebuild.
- Parser regressions verified the existing explicit-list ordering, 256-entry maximum, oversized lists, duplicate requests, 32 KiB file limits, valid modes/addresses/timing, and rejection of null/bool/number/string/object request fields. CAN requests remained rejected. The new auto example parsed successfully alongside existing examples.
- Additional malformed-map and 29-bit automatic-config/response-ID cases were added to the automatic test and rerun successfully.
- Existing diagnostic/core, expected-ECU, 70 ms deadline, pending/multi-frame, receive queues, timebase, storage/rotation, round delay, exit confirmation, OLED feedback timing, corrected link status and USB protocol tests passed.
- A final firmware rebuild succeeded after refining automatic/configured count metadata. Relevant diff checks passed.

The installed FlexCAN_T4 strncpy warning remains; no board libraries were edited. The fixed explicit example's layout-rule coverage remains 38/64 (59.4%), not overall standards compliance. Automatic polling does not add a complete J1979-DA catalogue or new data validators.

## Final build

- Firmware: **1.2.1-dev24**.
- HEX SHA-256: **4F9A3DA5739B7970855C844F88108B40BFEBC70760FC84E7812303B2DB729BB5**.
- FLASH code: 175592 bytes; data: 39980; headers: 8680.
- RAM1 variables: 229632; code: 172616; padding: 23992; free local space: 98048.
- RAM2 variables: 28800; remaining malloc/new space: 495488.
- Compared with the dev23 link report, RAM1 variables grew by 9216 bytes and reported local space decreased by the same amount. Runtime job capacity is reserved even outside automatic polling; PSRAM capture/text buffers remain unchanged. Link figures do not measure actual runtime PSRAM occupancy or stack high-water marks.

## Deployment and physical validation

This task compiled source but did not stop/reset/flash the connected logger, modify its SD configuration or record a new live automatic-polling run. The last verified installed firmware remains dev22. The earlier spare-ECU recording was not interrupted by this implementation work.

After a separately requested safe installation, test the empty-list example against actual spare-ECU maps and compare the generated list/results with a simultaneous CAN capture. Verify explicit-list compatibility, no-map/negative/malformed cases, no ECU, repeated NO PIDS scans, recovery to a different supported list, eight-ECU overflow, 29-bit use, round delay, exit/update while discovery is active, rotation and sustained bus/SD load. A full simulated namespace test is not evidence that a real vehicle supports all identifiers or that capture is loss-free under maximum load. Physical OLED/5-second retry behaviour and real measurement availability remain bench checks.

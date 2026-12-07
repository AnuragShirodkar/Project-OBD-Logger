# SkiDrive dev29 automotive firmware engineering review

Date: 2026-12-07. Source baseline: 06927b5 (firmware source from 94cb630), firmware 1.2.1-dev29, standard Teensy 4.1 prototype SKIDRIVE_T41_PROTO_A. Scope: current single-channel Classical CAN firmware, separate 11/29-bit OBD, passive CAN, SD, OLED/button navigation and USB update/storage interfaces. This is a source and host-test review, not a certification, an EMC/electrical assessment, an ISO 26262 assessment or proof of all vehicle compatibility. The logger was not accessed or flashed during this audit.

## Engineering decision

Retain this as a development/controlled-bench prototype. Do not label the present build production-validated or fully J1979-DA conformant. Prioritize the response-timer and transport defects before adding more user features; then close USB-storage recovery and power/update release gaps. Remove dead code separately after fixes, with no change to the agreed Mode 04 feature or separate addressing selection.

Priority P1 means fix or explicitly resolve before unattended/customer validation. P2 means a functional robustness issue to close before release. The findings below distinguish actual observed behavior from static failure paths and known platform limits.

## Findings requiring correction

### F01 — P1: multi-frame receive inactivity timeout can be bypassed

Evidence: DiagnosticCore.h:167 and :184. Consecutive-frame receive copies data and refreshes s.last without first checking whether the frame's captured time exceeded the 1000 ms receive-inactivity limit. That limit runs only in tick(). In the main sketch :1105, tick runs only after all receive queues are empty.

Host probe against the production header: first VIN frame at 6 ms, next consecutive frame at 1506 ms, final frame at 1516 ms, then tick. The 1500 ms gap was accepted as a POSITIVE VIN response; no ISOTP_TIMEOUT was reported. This demonstrates a violation of the implementation's own one-second inactivity policy; it is not a claim that 1000 ms is the normative value for every standard/edition.

Action: enforce the configured receive inactivity boundary using captured arrival time before accepting every consecutive frame. Abort that assembly, retain raw bytes and log the reason on expiry. Add exact-boundary, clock-wrap and delayed-main-loop regression tests, then repeat with a simulator/Kvaser trace.

### F02 — P1: busy receive queues can postpone request progress and hard deadlines

Evidence: main sketch :348 configures FIFO ACCEPT_ALL; filtering to OBD happens later at :1047. Timer servicing at :1105 and discovery/normal request submission at :1141 and later require capturePending()==0. The decoder processes only a bounded batch per loop.

Static failure path: a sustained receive backlog can keep the transaction active without calling tick, despite complete expected replies or the ten-second transaction deadline passing. Initial-response checks in receive reject late frames but do not end the transaction. New requests also wait for global queue emptiness. This is a starvation risk in source; no claim is made that it occurred in the supplied spare-ECU run.

Action: bound how much captured traffic must be drained before servicing a deadline; use arrival-time ordering so already-captured on-time replies remain valid. Separate unrelated raw traffic from transaction progress. Consider verified hardware OBD filters while retaining all selected-format matching responses. Validate at declared maximum CAN bitrate/load, smallest frames, eight responders and imposed SD stalls. Passing helper-unit tests does not exercise this main-loop scheduling path.

### F03 — P2: failed MTP upload can leave the button's SD exit blocked

Evidence: src/mtp/OBD_MTP.cpp:472 sets uploadPending after file creation; :203-205 clears it only when SendObject returns success. The upload implementation closes its file at :593 even on several error paths. The remaining guard flag is cleared by CloseSession (:171), but not by cancelling/re-requesting button exit.

A failed upload followed by a host that keeps the session open can therefore leave USB BUSY indefinitely even after the file is closed. The saved guard probe models this state and remains blocked after 60 seconds. This is a source/guard-model finding; a failing Windows file-copy test was not performed.

Action: implement explicit success/error/cancel cleanup for each upload path. Clear the pending flag only after the corresponding file/data phase is conclusively closed or aborted. Do not replace this with a blind timeout that interrupts a real transfer. Test disconnect, SD-full, write failure, cancelled copy and a successful next copy/exit. Keep the Copies done? confirmation: command inactivity cannot prove every pending Windows copy is finished.

### F04 — P2: logical elapsed timestamps become zero after about 24.9 days

Evidence: LogTimebase.h:22 interprets the uint32 elapsed difference as signed to distinguish pre-origin times. At 2147483648 ms, the probe returns zero instead of elapsed time. It continues clamping through the remainder of that unsigned clock cycle. Raw CAN-row timing uses the separate extended clock, so the two log views disagree. Rotation does not reset the origin.

Action: use a common extended timebase for both raw and logical timestamps, including status/rotation events. Test 2^31 and 2^32 millisecond boundaries without waiting weeks. Until corrected, specify a maximum recording duration below this boundary if long-running capture is offered.

## Hardening and release gaps — separate from the four findings

- Duplicate JSON names: ArduinoJson currently keeps the later value. The probe with address_bits 11 followed by address_bits 29 is accepted as 29-bit. Decide and document a strict configuration policy; rejecting duplicate keys before object deserialization would prevent ambiguous user/software settings. Do not confuse duplicate JSON keys with duplicate entries in requests, which are already rejected.
- Normal Teensy update trust: signed .skfw verification is in the PC/package workflow, not an authenticated boot chain in this prototype. The installed Teensy 1.62 core usb.c:841 arms reboot on 134-baud line coding without consulting prepare_update. A different host program can bypass the intended app's safe-stop/trust sequence. No invasive bypass was attempted. Keep the recovery route during development; production needs an approved secure-hardware/bootloader and key-provisioning design if unauthorized firmware rejection is a requirement. [PJRC code-security documentation](https://www.pjrc.com/teensy/td_code_security.html) explicitly distinguishes standard from securely locked boards. A .skfw signature is authentication of a package, not encryption of the HEX or hardware-enforced rejection of arbitrary code.
- Power interruption/hangs: the application has no implemented main-power-fail/backup-save state machine or application watchdog policy. Buffered data and FAT metadata are vulnerable to abrupt supply loss. Finish hardware power-fail sensing/backup sequencing, bounded save and watchdog recovery; measure actual worst-case close latency and SD behavior. Do not assume a fixed 200 ms reserve is sufficient.
- Mode 04: keep the requested function, but a long hold during OBD operation currently queues a destructive emissions clear without a separate clear-confirmation screen. It shares a navigation button. Agree on a customer warning/confirmation and permitted test conditions before release; do not silently remove or automatically trigger clearing. Functional broadcast success confirms only the observed/expected responders, not every physical vehicle module.
- Polling efficiency: the reviewed 02_OBD_1757338.LOG advertises 76 automatic jobs, but 25 Mode 02 requests repeatedly have no matching response (4875 timeouts); a sweep spends approximately 1750 ms on those waits alone. Add bounded retry/backoff and explicit unavailable-data reporting, rather than permanently declaring supported identifiers unsupported. Prefer slower/static information cadence for VIN/calibration/monitor data once requirements are agreed. The invalid hyphen-filled VIN must remain raw-recorded and flagged, not repaired into a valid VIN.
- Standards: J1979Validation.h explicitly covers selected layouts, not the whole October 2011 annex. The existing layout reporter measures 38/64 configured jobs, not an overall compliance percentage. Establish an authenticated requirements/edition baseline and lab acceptance plan covering application, transport and tool behavior. [Linux kernel ISO-TP documentation](https://docs.kernel.org/networking/iso15765-2.html) is useful implementation context for addressing, Flow Control and timeouts; it is not a substitute for the applicable normative standards.
- CAN filters are still a proposal: Config.h rejects a filters key. docs/can-filter-config-proposal.md labels the sample proposed. The current CAN mode records accepted Classical CAN frames; the software must not advertise configurable ID-range filtering as implemented.
- SD health: used-space display is explicitly estimated, and SD_FULL is not distinguished from every generic write failure. Decide the required customer indication and test near-full, full, missing, corrupted and slow cards. A clean visible footer is not, by itself, proof against a final write/flush failure.
- Test coverage: current tests exercise helpers/protocol logic and compile the board. There is no hardware-in-loop proof of OLED fault tolerance, CONFIG ERROR navigation, active-copy SD exit, real eight-ECU timing, maximum-load recording or interrupted update recovery in this review. Do not equate zero reported drops in one run with a measured zero-loss guarantee.

## Retain these design choices

Keep separate 11/29-bit selection, strict functional ID validation, no CAN transmission in passive mode, a single OBD transaction at a time, per-ECU support maps and conservative unsupported decisions. Keep short interrupt work, internal staging plus PSRAM backlog, capture timestamps, explicit overrun/drop/write counters and fault latching. Keep raw matching frames alongside assembled responses, long-payload preservation and file rotation, while testing those paths under load. Keep logging independent of a failed OLED, deliberate mode selection, exclusive logging/USB-storage ownership, permanent hardware-derived ID and bounded USB command/reply formatting.

The 8 KiB output batch, 128-line pump, 512-frame transfer quota and eight ISR passes serve different work-bounding purposes. Do not remove or increase them merely because PSRAM is available; justify changes with measured receive latency, queue peaks and SD write distribution.

## Remove or retire after the functional corrections

- responseSeen in the main sketch is assigned/reset but never read. configuredRate is likewise assigned without a consumer. Remove these dead state variables and assignments in a separate cleanup.
- canIdleExpired() is not called by the active firmware. Retire the dead helper after checking tests/callers; retain CAN_IDLE_TIMEOUT_MS because canTrafficRecent still uses it for activity indication.
- Review the old switchRequested/switchToCan direct-switch path against the now-confirmed exit-to-menu behavior. Prove it unreachable before deleting it; do not remove safety closure gates by accident.
- Keep historical test records and the archived OBD-only project, but exclude outdated flowcharts, unsigned/demo packages, bench trust material, development labels and obsolete feature claims from the customer release bundle. Do not delete source history or remove mandatory third-party licences.
- There is no active external-LED or second SD-button implementation to remove: the application configures the single GPIO40 button. Commented legacy library debug GPIO lines do not drive pins.

## Verification evidence and next order

Production source/firmware was not changed. tools/audit/dev29_probes.cpp compiles against the actual production headers. [Probe results](2026-12-07-dev29-probe-results.jsonl) contain direct outputs for the late-frame/timebase/configuration probes and the explicitly labelled failed-upload guard model. These are audit observations, not new tests requiring defects to remain present. Re-run them after fixes and change expected outcomes accordingly.

Reproduction from the active project folder: compile tools/audit/dev29_probes.cpp with C++11 and ArduinoJson include path, then run the resulting host executable. The existing test.ps1 was rerun during this audit: all 28 host executables completed successfully and the Teensy 4.1 serialmtp build passed, with FLASH code 176552/data 41004/headers 8744, RAM1 local free 96736 and RAM2 heap free 495488 bytes. This passing baseline does not cover or refute the new audit cases. The latest bench installation report records dev29 on SkiDrive_1757338; no new firmware was installed by the audit.

Fix F01/F02 first, then F03/F04; add regression tests for each defect. Agree Mode 04/customer security/power-fail policies, then validate parked-vehicle or simulator operation with a simultaneous Kvaser trace. Required evidence includes exact deadline boundaries, continued traffic during stop, no-clear navigation actions, both separate addressing modes, dropped/malformed/late responses, multi-frame assembly, SD stalls/failure/full and rotation, failed-copy recovery, repeated PC reconnection, power loss and interrupted firmware programming. Keep the software schema and requirements/flowcharts synchronized with the validated build before a release decision.

# SkiDrive OBD/CAN code flowcharts - dev15

Firmware source snapshot: **1.2.1-dev15**, commit **0b61feb**.
Prepared 30 November 2026. The original dev9 files and Canva design are unchanged.
No firmware, device configuration or SD files were changed for this documentation.

## Open and edit

- [New editable Canva design](https://www.canva.com/d/f5TcRwtyphZOKtf) (design ID DAHcarhOYIQ).
- [New 41-page PDF](SkiDrive_Code_Flowcharts_dev15.pdf).
- [Validated editable source deck](SkiDrive_Code_Flowcharts_dev15_final.pptx).
- [Changes since dev9](changes-since-dev9.md).
- [Source-file/function navigation and fingerprints](source-coverage.md).
- [Content checks](verification.json) and [Canva checks](canva-verification.json).
- [Reviewed flowchart specification](flowcharts.source.json).

The diagrams use separate editable text, boxes, decisions and routed lines.
Canva imports custom connector paths as native elements; moving a box may require
manually rerouting its arrows. Canva edits do not update these repository files
or vice versa. Use a new version when updating the reviewed snapshot again.

## What is included

Pages 1-33 retain the complete OBD and passive CAN paths from the original atlas,
with updated shared behaviour. Pages 34-37 expand the identity, CAN stop, USB
formatter and OLED updates. Pages 38-41 describe the external package, app,
service and bench-release workflows, not an in-Teensy flash installer.

The current code still selects exactly one operating mode per boot. OBD discovers
support and conservatively filters configured jobs, including per-ECU/ISO-TP and
request timing. CAN is Classical CAN listen-only, with idle SD access. Common
paths include staging/PSRAM queues, SD batching/rotation, timestamps, health
counters, Mode04 control, OLED and USB/MTP. Proposed configurable CAN ID filters,
CAN FD, automatic invalid-config fallback polling, backup-power save, production
security and automatic rollback must not be inferred from these diagrams.

## Page index

1. Firmware at a glance
2. Identity and independent timer
3. Setup: interfaces, storage and config selection
4. JSON: version, mode and common options
5. JSON: OBD addresses and request jobs
6. Setup: memory, log and CAN enable gates
7. Main loop: exact service order
8. CAN interrupt and receive callback
9. Receive queues, processing and raw export
10. Passive CAN recording control
11. OBD startup and discovery sequencing
12. Discovery maps, retries and range continuation
13. Supported jobs and expected responders
14. OBD polling priority and fair scheduling
15. Start a request and submit hardware TX
16. ISO-TP: receive frame dispatch
17. ISO-TP: consecutive frames and payload completion
18. Data validation: reviewed layouts and VIN
19. Response windows, pending and transaction end
20. Diagnostic events, traces and connection probes
21. Mode04: debounce, queue and confirmation
22. Text routing, console and SD batching
23. File selection, header and 250 MB rotation
24. Stop boundary, draining and SD handover
25. USB serial commands and update boundary
26. OLED status selection and precedence
27. OLED frame, equal gaps and I2C isolation
28. Active readiness decoding and raw trace helpers
29. MTP exposure, enumeration and hidden objects
30. Bundled MTP command dispatcher
31. MTP file/data transport and error boundaries
32. Fault gates and health counters
33. Present but inactive helper code
34. SkiDrive identity, profile and version strings
35. CAN stop guard and recording-integrity gates
36. USB snapshot formatting and escaped diagnostics
37. Two-second firmware and SD badge alternation
38. External app: accept or reject a signed .skfw
39. External app and firmware: normal USB-only update
40. Controlled service recovery and trust boundary
41. Bench release lifecycle and version-only tests

## Review and evidence

All 41 pages were rendered. Changed/new diagrams were inspected at full size;
21 inherited diagram bodies were pixel-identical to their dev9 reference body
regions. Actual PDF pages 25/35 and Canva pages 25/35/37/39 were spot-checked.
The corrected serial chart routes prepare_update to stop/preparation and query
commands to snapshot formatting. Footer text uses plain separators.

All 720 titles, node labels and detail notes were found in the PDF, editable deck
and full Canva text extraction. All 24 firmware source hashes were verified.
The deck passed package, layout/font and re-import checks and contains zero
flattened slide pictures. The Canva inspection on page 37 found an editable page
with 16 text elements, 40 shapes and a line; its read-only transaction was cancelled.
This is a spot-check of Canva editability, not individual inspection of every
Canva element. Transient thumbnails, inspection data and validation receipts
remain in the ignored build directory.

These checks establish artifact integrity and reviewed module/control-flow
coverage, not instruction-level completeness or independent external-driver,
certification, hardware-security or lossless-capture verification. The app's
implementation has not been inspected. App charts describe the integration
contract/reference checks and explicitly mark that external boundary.

## Build versus installed-device status

The atlas maps the dev15 source candidate. Dev13 USB-only readiness was verified
on hardware; the user reported dev14 updating successfully. Dev15 installation
and OLED V1.2.1 confirmation were still pending when this atlas was prepared.
A source/package diagram is not evidence that an update was installed.

## Regeneration

Use tools/flowcharts/source_flowcharts_dev15.py, build_flowcharts_dev15.mjs,
finalize_flowcharts_dev15.mjs and verify_flowcharts_dev15.py with the bundled
Python/Node runtime and its Artifact Tool/Graphviz libraries. The source builder
checks the pinned runtime snapshot; review code differences before targeting
another build. A new final output/receipt path is required for a subsequent
finalization, rather than overwriting reviewed files. Keep the dev9 tools/files.

# dev26 — responder-aware support-map discovery

The supplied trace showed 01 00 submitted at 69 ms, a reply at 75 ms, and 01 20 submitted at 139 ms. Active discovery previously returned no expected ECU set for every map request, so it always retained the initial 70 ms window even after receiving all relevant replies.

Discovery now keeps full windows for both base-map attempts of each service (01/02/06/09), then uses positive continuation bits to identify responders for later ranges. An eligible one-ECU continuation request completes after that ECU's valid terminal response; a three-ECU continuation request completes after all three, otherwise it retains the 70 ms initial deadline. ECUs explicitly advertising no continuation are excluded. Missing evidence, inventory overflow or unrelated requests retain full collection. New services must collect their own responders. This inventories observed diagnostic responders, not every physical vehicle ECU. Pending/multi-frame rules, raw capture, file format and JSON/USB schemas are unchanged. Post-discovery normal polling already supported expected-ECU early completion.

Validation: ./test.ps1 passed all 26 host executables (including the existing layout reporter) and compiled the Teensy 4.1 serialmtp firmware. The final additional discovery assertions were compiled and rerun successfully. Tests cover two full base windows, single and three-responder continuation completion, absent responders at the exact 70 ms deadline, unknown evidence, overflow, per-service base collection and excluding a non-advertising ECU. Existing pending/VIN assembly and scheduling regressions also passed. The existing installed FlexCAN_T4 strncpy warning remains. The layout reporter's unchanged 38/64 coverage is not overall standards compliance.

Memory: FLASH code 175784, data 41004, headers 8488; RAM1 variables 230912, code 172808, padding 23800, local free 96768; RAM2 variables 28800, heap free 495488 bytes.

Installed using the hidden standalone loader after SkiDrive_1757338 reported ready with no integrity faults and one USB application target was identified. HEX SHA-256: ae3386051d49bc6796dd96f6b6d0d037de01b741a35dc06ead9ccba01d1b2c49.

After reboot, device_info confirmed SkiDrive_1757338 / 1.2.1-dev26 / SKIDRIVE_T41_PROTO_A, operating_mode unknown at startup selection, SD mounted and OLED ready, no logging fault, zero SD failures/log drops/capture drops and can_esr1 0. Raw USB replies and upload output are saved locally under ignored build/dev26-bench/. No configurations were rewritten or recording started by this verification.

Still required: capture actual one-ECU and multi-ECU logs and verify that eligible continuation/measurement requests advance after the last expected response, while base discovery and missing responses keep the correct windows. USB verification and host tests alone do not establish live response timing or loss-free capture.

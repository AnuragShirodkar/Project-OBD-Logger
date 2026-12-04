# OBD round delay — dev21

## Setting for the Windows configuration software

Add the optional top-level field `round_delay_sec` to OBD configurations only. It is a whole number from 0 to 86400 seconds. Omitted or 0 means continuous polling, preserving dev20 behaviour. CAN rejects this OBD-only key; do not add it to config_can.json. Config versions, the independent 32 KiB file limits and 256 OBD entry limit are unchanged.

Recommended UI label: **Wait between OBD rounds (seconds)**.

Help text: **Request all enabled PIDs, save the results, then wait this many seconds before repeating. Set 0 to repeat continuously.**

Example: `"round_delay_sec": 100`. The file `config.obd.round-delay.example.json` contains 15 candidate live-data requests and this setting. Copy it as `/CONFIG/config_obd.json` only if those example requests and addressing suit the test. It does not assert that every vehicle supports them. Preserve the user's existing request list when adding this field to an existing config. Startup discovery still filters confirmed unsupported requests; the round covers enabled entries only, in configured order.

## Timing

1. Startup discovery runs as before. Its queries are not one of the periodic measurement rounds.
2. Send each enabled request once, collect its result, then continue to the next enabled request. The initial deadline remains 70 ms; valid ISO-TP and response-pending exchanges retain their longer limits. A timeout or negative response is a recorded result, not a reason to wait forever for that PID.
3. After the last enabled request finishes, drain the pending round text into the SD output, write and flush it. A write/flush fault stops recording; it never reports the round as saved or starts the waiting timer.
4. Start the configured delay **after saving**, not at round start or last submission. A round taking 2 seconds followed by a 100-second delay starts its next round about 102 seconds after the previous round began, plus normal processing/storage overhead.
5. Repeat from the first enabled entry. There is no per-PID delay and no catch-up burst.

The card/file remains open and USB storage remains hidden during the wait. Raw matching receive traffic is still captured; the delay controls scheduled OBD requests, not raw receive recording. Log time continues across the wait rather than resetting to zero.

Scheduled PID requests and ordinary connection probes pause during intentional waiting. This silence does not create a connection-loss error. OLED shows WAIT and a remaining-seconds countdown; its bottom connection line stops moving. During the flush phase it shows SAVING. Existing integrity faults or an already established lost connection retain their error handling. A disconnect occurring in the quiet period cannot be proven until communication is attempted again.

USB queries, stop/update preparation and the button remain responsive. Mode switching or SD selection saves/closes as before. A deliberate Mode 04 hold outside the menu is still permitted during a wait and does not become a scheduled PID or reset the countdown. Timed run duration includes the waiting time. Controller recovery resets the partial round; after valid contact returns, discovery refreshes and the enabled list starts again. No pause survives a new recording/restart.

Log comments identify ROUND_COMPLETE, ROUND_WAIT and ROUND_RESUME. ROUND_COMPLETE counts finished request attempts, including timeouts/negative results; it does not mean every measurement succeeded. The header states the configured round delay.

## Validation boundary

Host tests cover fifteen requests before waiting, filtering disabled tail entries, save-before-countdown, exact delay boundary, 0/default, integer/range/type rejection, CAN rejection, timer wrap and reset. These tests do not establish real SD persistence after power loss or real ECU timings. Bench-check a 100-second gap between the last completed/saved round and the next scheduled request, plus stop/mode switching/Mode 04 during a wait. Compare timestamps and error counters against a simultaneous CAN capture. No flowcharts were changed.

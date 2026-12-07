# Intermittent LINK LOST investigation — dev23 — 2026-12-07

## Finding

The user reported OBD alternating between LINK LOST and RECORDING on the spare ECU, running 1.2.1-dev22. The live evidence shows a display-liveness false positive: ordinary configured requests receive no usable replies, but connection probes continue to succeed. No controller recovery or declared communication loss occurred during the captured interval.

A 24-second USB observation was taken without stopping recording, changing CAN/configuration, or sending diagnostic requests from the PC. Only device_info/update_status were issued. The existing firmware itself continued the configured OBD traffic. The local raw capture is retained under ignored build/dev22-link-investigation/live-usb.txt (206124 characters, SHA-256 19E5A088A53F315B21615E6AFD1FCED89269F1337F6886E7E46C5E7267E5D63E).

## Observed traffic

The repeating configured requests were **02 03 00** and **02 04 00**. They produced repeated 70 ms NO_RESPONSE_TIMEOUT / EXPECTED_RESPONSE_MISSING results. That does not, by itself, prove that the PIDs are unsupported. The current round delay was 0 seconds, so this incident was not an intentional 100-second round pause.

The independently scheduled connection query **01 00** was answered by ECU 7E8 four times. The actual ASC Tx/Rx times, in seconds, were:

```
Tx 274.068055   Rx 274.077610   response about 9.555 ms
Tx 279.117052   Rx 279.127328   response about 10.276 ms
Tx 284.167055   Rx 284.177044   response about 9.989 ms
Tx 289.235054   Rx 289.236762   response about 1.708 ms
```

Each reply contained `06 41 00 BE 1F A8 13 00`. Replies were approximately 5.05 seconds apart. The dev22 OLED treated five seconds without a usable reply as LINK LOST, independently of the connection-probe result. There is therefore a brief interval where its age test declares loss immediately before the next successful probe returns. A subsequent valid reply refreshes contact time and the display returns to RECORDING. These are software capture/submission timestamps, not bus-edge timing measurements.

Latest captured counters:

```
RXdrops=0 logDrops=0 consoleDrops=0
seen=197904 drained=197904 buffered=0 peak=14 capacity=65536 hw_overruns=0
log_peak=11 log_capacity=4096 write_calls=314 max_write_us=16328
write_failures=0 unwritten_bytes=0
controller_restart_gaps=0 communication_lost=0
```

USB also reported no logging fault, no SD failure, SD mounted and OLED ready. CAN ESR1 was 262272; that raw register is retained as context, not interpreted as proof of bus-off. No BUS_OFF/TX_UNCONFIRMED/controller-restart event was observed in this interval. This is not an independent Kvaser comparison or proof of loss-free capture across the entire run.

## Correction

Dev23 separates recent activity from confirmed connection loss:

- Recent usable replies still control the LIVE badge and moving line.
- A stale reply can leave activity at WAIT without declaring the ECU disconnected.
- LINK LOST requires two missed connection probes or an existing communication-lost/controller-recovery state.
- Real storage/integrity faults still take precedence and retain existing stop rules.

The 70 ms initial-response deadline, probe scheduling/recovery, ISO-TP limits, selected PIDs, SD configuration and optional round-delay behaviour are unchanged. CAN-mode activity reporting is unchanged. Removing a false display error does not manufacture successful measurement responses; the selected freeze-frame requests still need ECU/configuration investigation.

## Validation

A regression test replays the observed 5.05-second successful probe spacing, including the interval after five seconds when activity is stale. It checks that this interval does not imply lost connection, while two missed probes, declared communication loss and controller recovery still do. It also covers no initial reply and activity-timer wrap. Full suite/build results and deployment status are recorded below after completion. Physical OLED observation after installing dev23 is still required; USB monitoring cannot directly observe the screen.

## Completed checks and deployment boundary

Full test.ps1 passed: 24 compiled host programs including the coverage reporter, then the Teensy 4.1 Serial+MTP build. The known installed FlexCAN_T4 strncpy warning remains; no library source was changed. The layout reporter remains 38/64 rules, not a standards-compliance percentage. Relevant diff checks passed.

Build: **1.2.1-dev23**. HEX SHA-256 **5500DA493ADB592E34ED0B56762F347FD2FE0DC85127E7802F1FDC6CAA97B229**. FLASH code 174440, data 30764, headers 8808 bytes. RAM1 variables 220416, local space 107264; RAM2 variables 28800, remaining heap space 495488. These link values do not measure runtime PSRAM occupancy.

The new firmware was not installed during this investigation. The spare-ECU run was left running on dev22; no stop, reset, SD access, configuration edit or flash was performed. Installation requires a separate safe stop and USB-only/CAN-disconnected condition. Continued recording and successful connection probes during observation do not establish that the selected freeze-frame measurements are available. After installation, validate the display over repeated successful probes and deliberately failed probes using the same ECU configuration; actual screen behaviour remains a physical bench check.

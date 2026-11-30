# Dev13 USB-only update preparation

Date: 30 November 2026. Unit: SkiDrive_1757338, known normal Teensy 4.1 prototype,
profile SKIDRIVE_T41_PROTO_A. User confirmed USB-only/CAN-disconnected for this
session. No SD configuration was changed; the existing OBD configuration remained.

## Installation and observed result

The old dev11 firmware reported failed for pending TX without an ECU. Its latest
SD log was copied over MTP and its dev11 header and CAPTURE_DRAINED verified before
the one-time controlled service upload. SD failures, capture drops and log drops
were zero. This was not a successful dev11 normal prepare_update operation.

Dev13 was installed with a hidden CLI process. The loader exited zero, then USB
readback verified the same SkiDrive_1757338 and SKIDRIVE_T41_PROTO_A with version
1.2.0-dev13. HEX SHA-256:
`a884f03795e92afd0e913fd8c7f56b7b1668afce650d43b7b81a024b3a401877`.

After the USB-only OBD request stopped without a confirmed transmission, all four
subsequent queries (device_info, prepare_update, update_status, prepare_update)
returned the following fields. Actual wire lines have @UPDATE followed by one
space, the JSON, and LF:

```json
{"protocol":1,"product":"SkiDrive","display_name":"SkiDrive OBD/CAN Logger","device_type":"OBD_LOGGER","id":"SkiDrive_1757338","firmware":"1.2.0-dev13","hardware":"SKIDRIVE_T41_PROTO_A","operating_mode":"obd","state":"ready","sd_mounted":true,"oled_ready":true,"logging_fault":false,"sd_failures":0,"log_drops":0,"capture_drops":0,"can_esr1":528,"stop_reason":"Transmission unconfirmed; stopping CAN and saving log","flash_enabled":false}
```

The raw CAN register remains nonzero; no status bits or recording counters were
fabricated or cleared to pass readiness. Repeated preparation was idempotent.
No ECU, car, CAN simulator or temporary CAN-mode JSON was used.

The closed `/LOGS/20_OBD_1757338.TXT` was copied through MTP and verified to contain
the dev13/SkiDrive header, TX_UNCONFIRMED, CAPTURE_DRAINED and CAN_STOPPED with
"Hardware freeze acknowledged; no further CAN transmissions". Recorded capture,
log-drop and hardware-overrun counts were zero. The file correctly records an
unconfirmed request rather than claiming a successful ECU response.

## Checks and limits

All host tests and final Teensy Serial+MTP compilation passed. New tests cover
CAN-stop acknowledgement, no-controller case, 250 ms timeout, clock wrap, repeated
preparation, and blocking readiness for each integrity/config/storage failure.
The final compile includes the CAN_STOPPED evidence record.

This verifies normal preparation in the USB-only/no-ack OBD scenario after the
initial service installation. It does not prove a signed installation through
the Windows app, active-traffic shutdown coverage, physical OLED appearance,
power-interruption recovery, or real SD/hardware fault injection. Those remain
separate bench tests. Test-key packages remain development-only.

During an additional handoff capture, one single-shot USB query received no reply
within 12 seconds. With the documented bounded retries, device_info returned on
attempt 2 after about 3.1 seconds and update_status on attempt 3 after about 6.1
seconds; both contained the same ready fields above. Immediate first-query USB
reliability is not established. The app must retain bounded query retries and
abort safely if identity/readiness cannot be obtained within its overall deadline.

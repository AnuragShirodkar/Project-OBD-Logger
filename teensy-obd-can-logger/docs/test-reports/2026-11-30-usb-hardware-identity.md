# Prototype USB identity and firmware installation

Date: 2026-11-30. Device: `OBD_1757338`. USB only; ECU/CAN disconnected,
as confirmed by the user. Existing SD configuration was preserved in CAN mode.

Installed `1.2.0-dev10-usb-handoff` using a hidden CLI loader process. No Program
button or graphical loader was needed. The previous dev9 firmware reported
`ready` before programming, with zero SD failures, log drops and capture drops.
No failed-preparation recovery bypass was used.

HEX SHA-256:
`e8abf1e40ef31362d1696f92ad0250ba8bd4917b24b838ef03eb798cb9dcf4bc`.
Loader exited zero, then USB identity and status were queried independently.

Both `device_info` and `update_status` returned:

```json
{"protocol":1,"product":"SkiDrive","display_name":"SkiDrive OBD/CAN Logger","device_type":"OBD_LOGGER","id":"OBD_1757338","firmware":"1.2.0-dev10-usb-handoff","hardware":"SKIDRIVE_T41_PROTO_A","operating_mode":"can","state":"ready","sd_mounted":true,"oled_ready":true,"logging_fault":false,"sd_failures":0,"log_drops":0,"capture_drops":0,"can_esr1":262288,"stop_reason":"No CAN traffic for more than 3 seconds","flash_enabled":false}
```

Each actual wire reply starts with `@UPDATE ` and ends with LF. The ID survived
the update. Hardware revision now reports the explicitly approved prototype
profile; this is a product compatibility value, not automatic PCB detection.

The no-traffic stop is expected for this disconnected CAN-mode test. The nonzero
raw CAN ESR1 register is recorded above; it is not replaced with a fabricated
zero. No live CAN throughput, OLED visual inspection, power-loss recovery,
signed customer-package installation or production PCB approval is proven here.

Before installation, the full host test suite and Teensy 4.1 Serial+MTP build
passed. USB formatter tests cover all four preparation states, field types,
diagnostic escaping and insufficient output buffers.

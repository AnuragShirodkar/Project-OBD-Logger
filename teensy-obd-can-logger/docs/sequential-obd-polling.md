# Sequential OBD requests

Enabled requests repeat in JSON list order, one transaction at a time. There is
no per-request period or extra 10 ms send gap. The next request starts at the next
main-loop opportunity after transaction completion and receive processing.
Example: all expected replies complete at 6 ms or 15 ms, so no deliberate wait
to 70 ms is added. Other ECU replies must not be cut off by the first responder.

```
"requests": [
  {"request": "02 03 00"},
  {"request": "02 04 00"}
]
```

Initial replies are due within 70 ms from request submission, independently for
each ECU. Missing replies do not restart that deadline when another ECU replies.
Late initial replies remain in raw capture but do not complete the transaction.
Multi-frame and NRC 78 responses started within that window retain the existing
one-second consecutive-frame inactivity and ten-second overall limits.

Discovery uses collection timing to avoid ending its initial ECU inventory on
the first answer. Normal polling uses known supported responders, including
observed ECUs with uncertain support. Unknown/no inventory or an overflow retains
the 70 ms collection window. These are observed responders, not proof that every
module in a vehicle has been discovered. This remains an eight-responder design.

New JSON examples omit interval_ms. For migration, well-formed old interval_ms
values are accepted but do not delay polling; malformed values are rejected.
The optional response_timeout_ms must be 70 if supplied. Config versions remain
1 (legacy OBD) and 2 (explicit operating_mode). No limit was raised: each selected
file independently has a 32768-byte cap and OBD allows 256 unique request entries.

Host tests cover 6/15 ms early replies, waiting for two ECUs, an exact 70 ms initial
deadline, late arrival before timer servicing, long VIN and pending responses,
256-entry cyclic order, disabled requests and JSON migration. Real ECU acceptance
and throughput require traffic tests; immediate scheduling is not a guarantee of
a particular per-PID update rate or standards certification.

## Optional delay between rounds (dev21)

Continuous sequencing remains the default. With top-level round_delay_sec > 0, complete the enabled request list once, write/flush the round, then wait the configured seconds before repeating. The initial 70 ms reply deadline is unchanged. See [OBD round delay](obd-round-delay.md) for schema, countdown, manual-button and recovery behaviour. CAN rejects this OBD-only key.

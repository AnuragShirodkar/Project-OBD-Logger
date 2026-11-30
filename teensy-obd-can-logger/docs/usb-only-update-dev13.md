# Dev13: USB-only update preparation

A vehicle or spare ECU is not required for firmware updating. Keep CAN wiring
disconnected, supply stable USB power, finish MTP transfers, and let the Windows
app use device_info, prepare_update and update_status as before. The packet
format, product/type tokens, prototype revision and SkiDrive ID are unchanged.

## What changes

An OBD request still needs ECU acknowledgement/response to succeed. Without an
ECU, a pending transmission ends communication and is recorded as TX_UNCONFIRMED;
it is not silently counted as a successful request. It no longer automatically
means that the SD recording itself is corrupt.

At stop (including prepare_update), the firmware disables further capture at the
recorded boundary, cancels the active diagnostic operation, requests CAN hardware
freeze, and polls for freeze acknowledgement. There is no unbounded busy-wait or
RX reset. Software-captured frames are drained and saved. Final file closure
requires the CAN stop to settle. A stop without acknowledgement after 250 ms is
failed, not ready. No further requests are scheduled during closure.

Ready requires a valid configuration, working SD, no logging fault, confirmed
CAN stop (or no controller started), zero SD failures/unwritten bytes, zero
capture/log drops or hardware overruns, empty capture/log queues and a successful
final write/flush/close path. A real recording failure is not cleared by repeated
prepare_update commands. Missing/invalid configuration or failed SD still blocks
the normal updater; use a separately controlled service route if necessary.

Once cleanly closed, prepare_update is idempotent and reports ready without
requiring an ECU or switching the SD config to CAN mode. The OLED shows UPDATE
READY after an explicit preparation request. Its right badge still alternates
the compact firmware version and SD usage every two seconds.

## App contract and deployment

The existing 18-field protocol remains compatible. Keep the package signature,
target, stable ID and safe-stop checks enabled. State ready, logging_fault false
and the recording counters must pass before entering HalfKay. After programming,
require the same ID/profile and exact target firmware version.
can_esr1 is a raw CAN register snapshot and can retain nonzero status/error bits
after communication stops. Do not equate every nonzero value with an SD fault or
require a fabricated zero; use the explicit readiness/fault/counter checks.

Dev11/dev12 cannot acquire this fix before it is installed. A known older unit
already stopped for pending TX needs a one-time controlled service installation,
with log closure and identity checks, rather than bypassing the normal app gate.
After installing dev13, OBD USB-only preparation no longer needs the temporary
CAN-config workaround. Reinstalling an older candidate restores its old behaviour.
No automatic rollback, in-app flash writer or locked-board support is added.

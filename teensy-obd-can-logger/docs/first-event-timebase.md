# First-event timestamps

ASC event time starts at zero on the first captured CAN frame in passive mode,
or the first accepted OBD request submission, including initial discovery.
Startup delay and waiting for the first CAN frame do not consume event time.
Tx still means hardware-mailbox submission, not confirmed physical delivery.

The anchor is set once per recording. File rotation and communication recovery
preserve it; a newly started mode/run gets a new anchor. The independent timer
and power-on clocks continue normally; this changes exported time origins only.

OBD matching frames received before the first request are preserved as
PRE_REQUEST_RX_POWER_ON comments with CAN ID, DLC, bytes and explicitly labelled
power-on milliseconds. They are not fake time-zero or underflowed ASC events.
Normal post-anchor diagnostic comments use elapsed milliseconds. PRE_START status
comments explicitly retain power-on milliseconds before an event anchor exists.
Software capture/submission timestamps are not bus-edge timing measurements.

The shared first-frame anchor is read/reset with interrupts masked. The existing
frame queues still hold captured absolute timestamps, so queue-processing delay
does not change the logged event time. First-event unit checks include zero,
elapsed microseconds, negative/pre-origin rejection, 64-bit times, millisecond
wrap, anchor reuse and per-run reset.

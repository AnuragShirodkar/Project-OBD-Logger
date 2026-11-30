# Dev12 firmware / SD badge

Compiled firmware: `1.2.0-dev12`. Installation through the Windows app is pending.
The prototype was last verified running dev11; do not claim this UI was seen on
hardware until the package test succeeds.

The top-left badge still shows OBD or CAN; the centre still shows LIVE, WAIT or
ERROR. Only the top-right 43-pixel badge alternates:

- First 2 seconds after entering the normal status screen: `V1.2.0`.
- Next 2 seconds: estimated SD usage, such as `SD:45%`.
- Repeat continuously, including while stopped or showing an error.

The firmware badge shows the compact base version to fit the existing font and
badge. The exact development build (`1.2.0-dev12`) remains in USB replies and log
headers. `SD:NO` and `SD:--` retain their existing meanings in the SD phase.
The middle message, equal badge spacing and moving connection line are unchanged.

Timing uses elapsed milliseconds and never calls delay(). Missed display refreshes
advance the phase without blocking capture. The initial branding splash remains;
the 2-second cycle starts when the normal status screen first appears. Millisecond
wrap is handled using unsigned elapsed-time arithmetic.

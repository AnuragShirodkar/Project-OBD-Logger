# Accidental-exit protection (updated in dev32)

Applies to OBD and CAN operation, including startup/discovery and an OBD round wait. The same pin-40 button is used; no new button, LED, USB command, JSON key or status-reply field is added.

## What the user sees

- Short press during operation: show **Exit logging?** with NO outlined first. The opening tap is consumed; it must not also toggle the answer to YES.
- Short press in the warning: toggle NO/YES. The selected answer has a rounded frame. Serial also reports the selection.
- Hold one second on NO: dismiss the warning; continue the same recording.
- Hold one second on YES: stop new requests, finish the active transaction within its existing deadlines, halt CAN, drain captured records, save/flush/finalize and close the log. Then show CAN/OBD/SD selection, with SD initially framed. Until closure completes, show SAVING. No USB SD access occurs just from exiting to this menu.
- Ten seconds without input: dismiss the warning and return to the operational display. A fresh press restarts this inactivity deadline. A confirmation hold in progress is not expired under the user.

Recording and receive processing continue while the warning is open. NO or inactivity cancellation does not stop/restart the file, reset timestamps/counters or reset the OBD round countdown. This is an overlay, not a pause. A separately configured duration limit, serial stop/update preparation or actual recording fault can still end the run and override the warning. Communication recovery follows its existing rules.

After confirmed exit, the menu cannot open a new recording until closure has succeeded. Closure failure keeps the error visible and blocks restart. Selecting OBD or CAN from the successfully closed state creates a new recording with its own file/time origin; NO/timeout never does that. Selecting SD deliberately exposes files under the existing MTP ownership rules. Once SD is exposed, restart after transfers as before.

## Mode 04 and button safety

A direct two-second hold in OBD outside the warning/menu still queues Mode 04, as previously agreed. This warning protects short presses; it does not replace that deliberate clear action. Warning and menu confirmation holds are consumed once. Continuing to hold or subsequently releasing cannot also send Mode 04, select another menu item or reopen the warning. A distinct release and new press are required.

The separately requested CLEAR OK duration is now **2000 ms**, down from 3000 ms. CLEAR FAIL remains 900 ms. Neither message duration blocks recording.

## Logging and tests

EXIT_WARNING, EXIT_CHOICE, EXIT_CANCELLED, EXIT_TIMEOUT and EXIT_CONFIRMED are ASC comments. They describe user actions, not CAN frames. The final STOP/fault and clean footer retain the existing meaning. EXIT_CONFIRMED means the user requested exit; it does not by itself prove that saving succeeded.

Host tests cover the NO default, both answer choices, exact 10-second inactivity boundary, a hold crossing the former idle deadline, repeated-event suppression, clock wrap, a real debounced tap/tap/hold/release sequence and independent OBD round-timer continuity. Mode 04 feedback tests verify the 1999/2000 ms success boundary, wrap and unchanged failure behaviour. Full firmware compilation and regression checks are recorded in the dated test report.

Physical tests remain necessary: confirm readability on the 128x32 OLED, continued frames while the overlay is visible, NO/timeout retaining the same file, YES closing before menu, no MTP exposure until SD selection, OBD round waits, physical Mode 04 hold separation, update/stop priority and real closure/storage faults. No flowcharts were generated or edited for this change.

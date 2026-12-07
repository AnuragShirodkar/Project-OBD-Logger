# dev27 — button access after faults and USB SD exit

Completed fault/configuration closure previously left closing/stop flags latched; the button guard checked these before permitting navigation even though finished was true. Finished-state navigation now remains available. Integrity faults still permit SD access but do not silently authorize another capture.

SD ACCESS uses Copies done? with NO default, tap to select and a two-second hold to confirm. Ten seconds without input cancels the warning. YES requests a controlled restart to the selector after a two-second MTP command quiet period, no queued inbound packet and no open SendObjectInfo upload. The project-local MTP responder stops USB, closes cached file/index handles and resets; newly booted storage remains hidden. A tap during USB BUSY cancels the request. prepare_update also cancels it. An abandoned upload is not force-expired. Users must finish Windows file copies before confirming; a firmware idle timer cannot prove the Windows copy queue has completed. USB briefly disconnects/reconnects.

All 27 host executables completed successfully. The board build initially identified an unavailable __DSB intrinsic; corrected to the target-supported dsb instruction and the Teensy 4.1 serialmtp build passed. The existing FlexCAN_T4 library warning remains. Host checks cover no unsolicited exit, exact idle boundary, commands/queued packets/open uploads preventing exit, cancellation, timestamp wrap and NO/YES/timeout confirmation.

Not flashed as a separate build. Physical CONFIG ERROR navigation, file-copy concurrency, USB reconnection and return-to-selector tests remain required. Build output and host checks do not establish those hardware behaviors. This commit is separate from the pending combined-address OBD feature.

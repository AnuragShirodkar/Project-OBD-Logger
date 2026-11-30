# CLI loader redistribution decision

Reviewed 2026-11-30. The pinned PJRC CLI source permits redistribution under
**GNU GPL version 3**. No separate permission is needed for uses permitted by
those terms. Uses beyond those terms need permission; none has been requested.

Ship the standalone loader executable with its exact corresponding source,
build instructions, copyright, GPL and applicable toolchain notices. Keep it a
separate process; do not copy/link its code into the proprietary app under the
assumption that it is unrestricted. Assess the team's actual integration and
installer/EULA against GPL before customer distribution.

The reviewed distribution is in `third_party/teensy-loader-cli` relative to the
active project root. The software handoff ZIP preserves that same path.
Its README records upstream revision, build command and primary references;
`provenance.json` records the executable and source hashes.

This decision does not license PJRC's graphical loader or other tools. Hidden
execution avoids a popup; it does not remove licence/notice obligations or
guarantee that the underlying hardware platform cannot be identified.

The app must separately implement the package signature, target compatibility,
readiness and post-restart checks in this handoff. The loader does not implement
those product checks and the normal Teensy does not enforce them in hardware.

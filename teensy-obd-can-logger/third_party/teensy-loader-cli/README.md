# Standalone Teensy CLI loader distribution

Copyright 2008-2016, PJRC.COM, LLC. Licensed under GNU GPL version 3.
This third-party component is separate from SkiDrive firmware and the Windows app.

Upstream: https://github.com/PaulStoffregen/teensy_loader_cli

Pinned revision: `03fca4156c244c7ad36bd368cf6e24531dbd566a`.
The unmodified CLI C source, upstream makefiles, README and licence are in `source`.
No example firmware or separate rebootor program is used to build this executable.

The Windows executable in `bin` was built from that C source with MinGW.org
GCC 6.3.0, as a 32-bit Windows PE executable. Run `./build.ps1 -Compiler
C:/MinGW/bin/gcc.exe` to rebuild using that toolchain, or supply a compatible
MinGW GCC path. The script records the exact compiler flags. Other compiler
versions can produce different binary hashes. Build metadata and SHA-256 hashes
are in `provenance.json`. Required Windows system DLLs are not distributed here.

## Conditions when distributing

Keep the copyright, GPL licence and warranty disclaimer. Supply this matching
source, build script and licences with the executable in the installer/download,
at no extra charge. Preserve recipients' GPL rights; the application's EULA must
not apply conflicting restrictions to this component. If modifying the loader,
mark the changes and distribute corresponding source under GPLv3.

The intended integration launches this independent executable through a normal
subprocess with a HEX path. It does not copy or link loader code into the app.
Whether a particular combined application is a derivative work depends on its
actual integration; this bundle does not grant a blanket proprietary-use licence.
The upstream source says to ask PJRC for permission for use beyond GPLv3.

The GPL permission here covers this CLI, not the graphical Teensy Loader,
Teensyduino, HalfKay firmware, PJRC trademarks, or endorsement of SkiDrive.
Keep third-party notices accessible even if the loader runs with its window hidden.

## Invocation

After the app has verified the package, safely stopped the selected logger and
entered HalfKay, launch `bin/teensy_loader_cli.exe --mcu=TEENSY41 -v firmware.hex`.
Use a hidden process, capture its output, enforce a finite timeout, and check the
same device ID and expected firmware after restart. Require only one target
Teensy connected. Do not add `-w` (indefinite wait) or broad `-s` reboot discovery.
No-argument invocation only displays help and exits nonzero; it does not flash.

This is the normal-board HEX path, not a validated Lockable Teensy/EHEX updater.
This executable is not placed inside customer `.skfw` firmware packages; it is
an app dependency shipped with its source and notices.

## Primary references checked 2026-11-30

- https://www.pjrc.com/teensy/loader_cli.html
- https://github.com/PaulStoffregen/teensy_loader_cli/blob/03fca4156c244c7ad36bd368cf6e24531dbd566a/teensy_loader_cli.c
- https://www.gnu.org/licenses/gpl-3.0.html (especially section 6)
- https://www.gnu.org/licenses/gpl-faq.html#MereAggregation

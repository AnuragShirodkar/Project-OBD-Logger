"""Build a checked developer handoff, never a flashable customer release."""
import hashlib
import json
from pathlib import Path, PurePosixPath
import re
import zipfile


ROOT = Path(__file__).resolve().parents[2]
OUTPUT = ROOT / 'docs/software-handoff/SkiDrive_Updater_Software_Handoff.zip'
INTRO = '''# SkiDrive updater integration handoff

Prepared 2026-11-30 for the Windows software team. This developer ZIP is not a
customer firmware update and must not be passed to the programming tool.

Start with these files:

- [Simple PDF acceptance rules and test credentials](output/pdf/SkiDrive_Firmware_Update_Rules.pdf)
- [Exact device_info / update_status protocol](docs/firmware-package/firmware-update-usb.md)
- [Wire reply schema](docs/firmware-package/usb-update-reply.schema.json)
- [Four wire examples](docs/firmware-package/examples/usb-update-replies.jsonl)
- [Firmware package and app checks](docs/firmware-package/README.md)
- [Approved prototype hardware](docs/firmware-package/prototype-hardware.md)
- [Standalone CLI, source and licence instructions](third_party/teensy-loader-cli/README.md)
- [USB-only OBD update verification](docs/test-reports/2026-11-30-dev13-usb-only-update.md)
- [Real dev13 test-key package and app setup](docs/firmware-package/bench/1.2.0-dev13/README.md)

The current prototype reports SKIDRIVE_T41_PROTO_A on firmware
1.2.0-dev13. Its hardware-derived numeric serial stays unchanged after updating; dev11 renames the ID prefix to SkiDrive_.
Production hardware must have its own approved compatibility profile.

The .skfw inside docs/firmware-package/template/ is deliberately non-installable. It is for testing
the app's import and rejection path only. No approved customer release or private
signing key is included. Generate and sign a real firmware package separately.

The separate bench/1.2.0-dev13 directory contains a real dev13 firmware package
signed with a test-only key. Its public key must be deliberately provisioned in
the test app. This candidate is not a production/customer release and has not
been installed through the Windows app yet. Service installation and USB-only
preparation were verified on the prototype. Never trust its test key in production.

The CLI is a separate GPLv3 component: distribute its matching source, build
instructions and notices with the app dependency. Review the actual app integration
and installer/EULA against those terms. Do not strip its copyright or licence.
The GUI Teensy Loader is not included or licensed by this handoff.

From this extracted handoff root, run the package validation reference tests:

    python -m unittest discover -s tools/firmware-package -p 'test_*.py' -v

Install cryptography in your development environment to run signed-package tests.
SHA256SUMS.json covers every delivered file except itself. Verify hashes before
sharing. Hashes detect accidental changes, not authenticity; this ZIP is not signed.
Normal Teensy remains reprogrammable outside the app. Hardware-enforced security,
dual-image rollback and a validated Lockable Teensy installer are not provided.
'''


def sha(data):
    return hashlib.sha256(data).hexdigest()


def main():
    files = {'README.md': INTRO.encode()}
    for directory in ['docs/firmware-package', 'third_party/teensy-loader-cli']:
        for path in sorted((ROOT / directory).rglob('*')):
            # Ad-hoc download/share ZIPs are not source inputs to this handoff.
            # Only the deliberate .skfw update containers belong inside it.
            if path.is_file() and path.name != '.gitattributes' and path.suffix.lower() != '.zip':
                files[path.relative_to(ROOT).as_posix()] = path.read_bytes()
    for name in ['package_tool.py', 'test_package_tool.py', 'build_software_handoff.py', 'create_update_rules_pdf.py']:
        key = 'tools/firmware-package/' + name
        files[key] = (ROOT / key).read_bytes()
    for key in ['docs/test-reports/2026-11-30-dev13-usb-only-update.md',
                'docs/usb-only-update-dev13.md', 'docs/oled-dev12.md',
                'output/pdf/SkiDrive_Firmware_Update_Rules.pdf']:
        files[key] = (ROOT / key).read_bytes()

    # Catch missing local Markdown references, the original handoff problem.
    for name, data in files.items():
        # Unmodified upstream README also describes optional Linux/rebootor
        # files outside this Windows CLI build; preserve it, do not rewrite it.
        if not name.endswith('.md') or name.startswith('third_party/teensy-loader-cli/source/'):
            continue
        for link in re.findall(r'\]\(([^)]+)\)', data.decode('utf-8')):
            if '://' in link or link.startswith(('#', 'mailto:')):
                continue
            target = str(PurePosixPath(name).parent / link.split('#')[0])
            if target not in files:
                raise ValueError(f'Missing handoff link: {name} -> {link}')

    provenance = json.loads(files['third_party/teensy-loader-cli/provenance.json'])
    for name, expected in provenance['sha256'].items():
        if sha(files['third_party/teensy-loader-cli/' + name]) != expected:
            raise ValueError(f'Loader provenance mismatch: {name}')
    fixture = files['docs/firmware-package/examples/usb-update-replies.jsonl']
    assert b'\r' not in fixture, 'Wire fixtures must use exact LF endings'
    states = set()
    for line in fixture.splitlines():
        assert line.startswith(b'@UPDATE ')
        reply = json.loads(line[8:])
        assert reply['hardware'] == 'SKIDRIVE_T41_PROTO_A'
        states.add(reply['state'])
    assert states == {'not_prepared', 'preparing', 'ready', 'failed'}

    checksums = {name: sha(data) for name, data in sorted(files.items())}
    files['SHA256SUMS.json'] = (json.dumps(checksums, indent=2) + '\n').encode()
    OUTPUT.parent.mkdir(parents=True, exist_ok=True)
    with zipfile.ZipFile(OUTPUT, 'w', compression=zipfile.ZIP_DEFLATED) as archive:
        for name, data in sorted(files.items()):
            info = zipfile.ZipInfo(name, (2026, 11, 30, 0, 0, 0))
            info.compress_type = zipfile.ZIP_DEFLATED
            archive.writestr(info, data)
    with zipfile.ZipFile(OUTPUT) as archive:
        assert archive.testzip() is None
        assert len(archive.namelist()) == len(set(archive.namelist()))
        for name, expected in checksums.items():
            assert sha(archive.read(name)) == expected
    print(f'Checked {len(files)} files: {OUTPUT}')
    print(f'ZIP SHA256: {sha(OUTPUT.read_bytes())}')


if __name__ == '__main__':
    main()

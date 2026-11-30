"""Create the concise software-team acceptance guide from current bench metadata."""
from pathlib import Path
from xml.sax.saxutils import escape
import hashlib
import json
from reportlab.lib import colors
from reportlab.lib.enums import TA_LEFT
from reportlab.lib.pagesizes import A4
from reportlab.lib.styles import ParagraphStyle
from reportlab.pdfbase import pdfmetrics
from reportlab.pdfbase.ttfonts import TTFont
from reportlab.platypus import SimpleDocTemplate, Paragraph, Spacer, PageBreak

ROOT = Path(__file__).resolve().parents[2]
BENCH = ROOT / 'docs/firmware-package/bench/1.2.0-dev13'
OUTPUT = ROOT / 'output/pdf/SkiDrive_Firmware_Update_Rules.pdf'
manifest = json.loads((BENCH / 'manifest.json').read_text())
key = json.loads((BENCH / 'test-key-info.json').read_text())
assert hashlib.sha256((BENCH / key['public_key_file']).read_bytes()).hexdigest() == key['public_key_sha256']

font = 'Helvetica'
bold = 'Helvetica-Bold'
if Path('C:/Windows/Fonts/segoeui.ttf').exists():
    pdfmetrics.registerFont(TTFont('Guide', 'C:/Windows/Fonts/segoeui.ttf'))
    pdfmetrics.registerFont(TTFont('GuideBold', 'C:/Windows/Fonts/segoeuib.ttf'))
    pdfmetrics.registerFontFamily('Guide', normal='Guide', bold='GuideBold')
    font, bold = 'Guide', 'GuideBold'

ink = colors.HexColor('#15313D')
teal = colors.HexColor('#007D79')
red = colors.HexColor('#A52F35')
styles = {
    'title': ParagraphStyle('title', fontName=bold, fontSize=23, leading=27, textColor=ink, spaceAfter=10),
    'subtitle': ParagraphStyle('subtitle', fontName=font, fontSize=10.5, leading=14, textColor=colors.HexColor('#506670'), spaceAfter=14),
    'h': ParagraphStyle('h', fontName=bold, fontSize=12, leading=16, textColor=teal, spaceBefore=10, spaceAfter=5),
    'body': ParagraphStyle('body', fontName=font, fontSize=10.1, leading=14, textColor=ink, spaceAfter=7),
    'small': ParagraphStyle('small', fontName=font, fontSize=9.2, leading=12.7, textColor=ink, spaceAfter=6),
    'code': ParagraphStyle('code', fontName='Courier', fontSize=9, leading=13, textColor=ink, spaceAfter=7),
}
story = []


def p(text, style='body'):
    story.append(Paragraph(text, styles[style]))


def h(text):
    p(text, 'h')


def rule(label, text):
    color = '#007D79' if label == 'ACCEPT' else '#A52F35'
    p(f'<font color="{color}"><b>{label}</b></font>  {text}')


def literal(value):
    p(escape(value), 'code')


def new_page(title, subtitle):
    if story:
        story.append(PageBreak())
    p(title, 'title')
    p(subtitle, 'subtitle')


new_page('Firmware update rules',
         'SkiDrive | What the Windows app must accept and reject | Normal Teensy 4.1 path')
h('1. Select the correct file')
rule('ACCEPT', 'One <b>.skfw</b> file in both the file picker and drag-and-drop. Match the extension without case sensitivity. Open it internally using a ZIP library; no customer extraction is needed.')
rule('REJECT', 'A folder, standalone HEX, outer download ZIP, or another file type as the update input. A valid extension alone is never proof of a valid update.')
p('Windows may report a custom .skfw MIME type as unknown. Do not reject it only for that reason; validate the actual container.', 'small')
h('2. Check the container and manifest')
p('A signed package must contain exactly these four files at its root:', 'body')
literal('manifest.json  |  firmware.hex')
literal('release-notes.txt  |  signature.ed25519')
rule('ACCEPT', 'UTF-8 JSON with all required fields, the supported format/version and <b>package_kind = release</b>. Check the supplied manifest schema and reference validator.')
rule('REJECT', 'Missing/extra files, directories, path traversal, duplicate ZIP names or JSON properties, links, encrypted entries, malformed ZIP/JSON, or unsupported fields/formats. An <b>integration-template</b> may be previewed but never installed.')
p('<b>Limits:</b> package file and total expanded content: 16 MiB each; manifest: 16 KiB; release notes: 64 KiB; signature: exactly 64 raw bytes. Read bounded content; never extract untrusted paths.', 'small')
h('3. Verify authenticity and firmware')
rule('ACCEPT', 'Ed25519 verification against an independently approved app-trusted public key. Verify the signature over the <b>exact manifest bytes</b>, without reformatting JSON. Compute the HEX text size and SHA-256 and match the signed manifest.')
rule('REJECT', 'Unknown/wrong key, missing/invalid signature, altered manifest, or a size/hash mismatch. Never trust a key merely because an update package supplies it.')
p('Also check Intel HEX record lengths/checksums, a final EOF, no overlapping data, and data addresses within 0x60000000 to 0x607BFFFF. Valid HEX alone does not prove a bootable application. Release notes are informational, not instructions or authority to install.', 'small')

new_page('Values and test credentials',
         'Current prototype and dev13 bench package | These values are case-sensitive')
h('4. Match the signed package to the selected device')
for label, value in [
    ('format', 'skidrive-firmware-package'), ('format_version', '1'),
    ('package_kind', 'release'), ('product', 'SkiDrive'), ('device_type', 'OBD_LOGGER'),
    ('target.board', 'teensy41-standard'), ('target.mcu', 'IMXRT1062'),
    ('target.hardware_revisions', '["SKIDRIVE_T41_PROTO_A"]'), ('target.usb_update_protocol', '1'),
]:
    p(f'<b>{escape(label)}:</b> {escape(value)}', 'small')
p('OBD_LOGGER is the existing compatibility token, even though the public ID uses SkiDrive. Do not replace it with a new name in validation.', 'small')
rule('REJECT', 'Product/type/protocol mismatch; hardware missing from the signed approved list; unassigned, unknown or locked hardware. This path supports a <b>known normal, non-lockable Teensy 4.1 / IMXRT1062</b>. The USB hardware string alone does not prove the physical board/security type.')
h('5. Bench signing key - not for production')
p(f'<b>Algorithm:</b> Ed25519<br/><b>Key ID:</b> {escape(key["key_id"])}<br/><b>Public-key file:</b> test-signing-public-key.bin (32 raw bytes, not PEM)', 'small')
p('<b>Public-key SHA-256:</b>', 'small')
literal(key['public_key_sha256'])
p('<b>Public key in Base64</b> (decode to exactly 32 bytes):', 'small')
literal(key['public_key_base64'])
p('Confirm the fingerprint and hardware/provisioning record through the trusted company channel before adding the key to the <b>test app</b>. <b>Reject this bench key in production.</b> No password or private key is required by the updater. The private signing key must never be shipped in the package, app or repository.', 'small')
h('6. This bench example')
p('<b>Selected API ID:</b> SkiDrive_1757338<br/><b>Windows name:</b> SkiDrive_1757338 (same text today; not proof of identity)<br/><b>Hardware revision:</b> SKIDRIVE_T41_PROTO_A<br/><b>Expected target firmware:</b> 1.2.0-dev13', 'small')
p('Do not hardcode this serial or dev13 as the only future accepted device/version. Save the actual selected API ID and use the authenticated manifest for the target version. This unit already runs dev13.', 'small')

new_page('Prepare, install and verify',
         'No car or ECU is needed | A valid file does not by itself authorize flashing')
h('7. Confirm identity and version policy')
p('Discover the selected USB serial device and read <b>device_info</b>. Use newline-delimited <b>@UPDATE </b> JSON replies and ignore other console output. USB names, COM numbers and HalfKay appearance alone are not device identity.', 'body')
rule('REJECT', 'Missing/malformed identity or incompatible hardware. Require exactly <b>one Teensy/bootloader device</b> connected before programming; disconnect other Teensy devices and never guess among targets.')
p('Accept the version form <b>x.y.z-devN</b>; compare numeric base versions and numeric development counters (dev13 follows dev12). A stable release follows its development builds. Block ordinary downgrades. An equal version may show "Already up to date"; a bench/repair reinstall must be explicit and pass every other check.', 'small')
h('8. Safely prepare over USB')
p('Disconnect CAN/vehicle wiring, keep stable USB power, and finish SD/MTP transfers. Send <b>prepare_update</b>, then poll <b>update_status</b>. With dev13, keep the existing valid OBD config; a temporary CAN-mode config is not needed.', 'body')
rule('ACCEPT', '<b>state = ready</b>, <b>logging_fault = false</b>, zero sd_failures/log_drops/capture_drops, correct identity and compatible hardware. Firmware must have stopped CAN and saved/closed its recording.')
rule('REJECT', 'failed, unresponsive preparation, genuine SD/write/data-loss faults, or a CAN-stop timeout. Wait while preparing. Do not clear counters or bypass a failed stop. Older dev11/dev12 units may need a controlled initial service upgrade.')
p('<b>Do not misread these fields:</b> flash_enabled remains false because programming is handled by the separate bootloader. Do not wait for true. can_esr1 is a raw CAN register; a nonzero value alone is not an SD fault.', 'small')
h('9. Program, then verify the same logger')
p('After all checks pass: trigger the selected port at <b>134 baud</b>, close serial, wait for HalfKay <b>VID 16C0 / PID 0478</b>, and run the approved CLI hidden with the verified HEX. Capture output/exit code, use a finite deadline and prevent duplicate upload jobs.', 'body')
rule('ACCEPT', 'After restart, fresh USB readback must show the <b>same API ID</b>, compatible product/hardware and <b>exact target firmware version</b> from the signed manifest.')
rule('REJECT', 'Wrong ID/version/profile, no application return, programming error or timeout. Loader exit zero alone is not success. Do not automatically retry an uncertain flash; use the separate service recovery route. No automatic rollback is promised.')
p('<b>Suggested app deadlines:</b> 3 s/query with up to 2 retries; 30 s total preparation; 15 s bootloader entry; 120 s programming; 30 s application return. Bench USB queries needed retries, so do not assume an immediate first reply. Validate these app deadlines on the target Windows setup.', 'small')


def page_frame(canvas, doc):
    width, height = A4
    canvas.setFillColor(teal)
    canvas.rect(0, height-9, width, 9, fill=1, stroke=0)
    canvas.setStrokeColor(colors.HexColor('#D7E3E5'))
    canvas.line(44, 41, width-44, 41)
    canvas.setFont(font, 8)
    canvas.setFillColor(colors.HexColor('#5D717A'))
    canvas.drawString(44, 27, 'SkiDrive | Software integration | Revision 1 | 30 Nov 2026')
    canvas.drawRightString(width-44, 27, f'{doc.page} / 3')


OUTPUT.parent.mkdir(parents=True, exist_ok=True)
doc = SimpleDocTemplate(str(OUTPUT), pagesize=A4, rightMargin=44, leftMargin=44,
                        topMargin=35, bottomMargin=55, title='SkiDrive Firmware Update Rules',
                        author='Skillicon Technologies')
doc.build(story, onFirstPage=page_frame, onLaterPages=page_frame)
print(OUTPUT)

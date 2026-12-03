"""Build the complete native-Word presenter guide and its coverage manifest.

Run with the bundled Python from the repository root. Final PDF is rendered
from the Word document, so page layout can be checked before delivery.
"""
import hashlib
import importlib.util
import json
from pathlib import Path

from docx import Document
from docx.enum.text import WD_ALIGN_PARAGRAPH
from docx.oxml import OxmlElement
from docx.oxml.ns import qn
from docx.shared import Inches, Pt, RGBColor

from presenter_guide_content import EXPLANATIONS, NOTES

ROOT = Path(__file__).resolve().parents[3]
PROJECT = ROOT / 'teensy-obd-can-logger'
DEST = PROJECT / 'docs/flowcharts/presenter-guide-2026-12-03'
DEST.mkdir(parents=True, exist_ok=True)
spec = importlib.util.spec_from_file_location('labels', Path(__file__).with_name('edit_presenter_flowcharts.py'))
labels = importlib.util.module_from_spec(spec)
spec.loader.exec_module(labels)
atlas = json.loads((PROJECT / 'docs/flowcharts/dev15/flowcharts.source.json').read_text(encoding='utf-8'))
titles = {page['number']: page['title'] for page in atlas['pages']}
refs = {page['number']: page['refs'] for page in atlas['pages']}
diagram = PROJECT / 'output/pdf/SkiDrive_Flowcharts_Clear_Wording.pdf'

doc = Document()
sec = doc.sections[0]
sec.page_width = Inches(8.5)
sec.page_height = Inches(11)
sec.top_margin = sec.bottom_margin = sec.left_margin = sec.right_margin = Inches(1)
sec.header_distance = sec.footer_distance = Inches(.45)
for style in doc.styles:
    if not hasattr(style, 'font'):
        continue
    style.font.name = 'Times New Roman'
    style.font.color.rgb = RGBColor(0, 0, 0)
    style.element.get_or_add_rPr().rFonts.set(qn('w:eastAsia'), 'Times New Roman')
    if hasattr(style, 'paragraph_format'):
        style.paragraph_format.line_spacing = 1.1
    for fonts in style.element.xpath('.//w:rFonts'):
        for key in list(fonts.attrib):
            if key.endswith('Theme'):
                del fonts.attrib[key]
doc.styles['Normal'].font.size = Pt(12)
doc.styles['Normal'].paragraph_format.space_after = Pt(6)
doc.styles['Title'].font.size = Pt(19)
doc.styles['Heading 1'].font.size = Pt(15)
doc.styles['Heading 2'].font.size = Pt(12)
for name in ['Heading 1', 'Heading 2']:
    doc.styles[name].paragraph_format.keep_with_next = True
    doc.styles[name].paragraph_format.space_before = Pt(12)
    doc.styles[name].paragraph_format.space_after = Pt(6)
for border in doc.styles['Title'].element.xpath('./w:pPr/w:pBdr/w:bottom'):
    border.set(qn('w:val'), 'nil')
header = sec.header.paragraphs[0]
header.text = 'SkiDrive firmware flowcharts — Presenter guide'
header.runs[0].font.size = Pt(9)
footer = sec.footer.paragraphs[0]
footer.alignment = WD_ALIGN_PARAGRAPH.CENTER
footer.add_run('Page ').font.size = Pt(10)
field = OxmlElement('w:fldSimple')
field.set(qn('w:instr'), 'PAGE')
footer._p.append(field)

def para(text, label=None):
    p = doc.add_paragraph()
    if label:
        p.add_run(label + ' ').bold = True
    p.add_run(text)
    p.paragraph_format.widow_control = True
    return p

def link(text, url):
    p = doc.add_paragraph()
    rel = p.part.relate_to(url, 'http://schemas.openxmlformats.org/officeDocument/2006/relationships/hyperlink', is_external=True)
    h = OxmlElement('w:hyperlink'); h.set(qn('r:id'), rel)
    r = OxmlElement('w:r'); t = OxmlElement('w:t'); t.text = text
    r.append(t); h.append(r); p._p.append(h)

doc.add_paragraph('SkiDrive presenter guide', 'Title')
para('Every labelled block and decision in the 41-slide firmware flowchart')
para('Prepared 3 December 2026. Current source checked: 1.2.1-dev16, commit 49b2be6. This is an explanation guide; it does not change firmware or the diagrams.')
para('Use this alongside the clear-wording presenter edition. Each slide section repeats every labelled shape in that slide and explains its meaning and purpose. Blocks are numbered for this guide; these numbers are not firmware values or sequence numbers on the CAN bus.')
link('Open the editable Canva flowcharts', 'https://www.canva.com/d/hTy8ov1_K-bphF5')
para('Diagram companion: SkiDrive_Flowcharts_Clear_Wording.pdf, 41 pages. Coverage: 484 labelled shapes. The earlier dev15 source atlas contains 485 nodes; the edited presenter slide 4 combines/removes one earlier shape, so this guide follows the 484 shapes actually labelled in the revised presenter edition.')
doc.add_heading('How to read the explanations', 1)
para('A rectangle describes an action. A diamond asks a question or chooses a route. Yes means its stated condition is true; No means false. Rounded start/end boxes mark an entry or return point. An arrow returning to an earlier box means repeat, not restart the entire device.')
para('Each block entry gives the action or condition and why it contributes to the logger. The opening sentence for each slide is a short presentation line. The final important note gives an example, a limit or a warning against an incorrect claim.')
para('Pages 1–37 describe firmware and its bundled USB library. Pages 38–41 describe the intended Windows updater, service and release workflow. They are an integration contract; this guide is not an audit of the software team’s application implementation.')
doc.add_heading('Important distinctions before presenting', 1)
for label, text in [
    ('OBD and CAN', 'OBD mode actively sends requests and receives OBD replies over Classical CAN. CAN mode passively records frames and does not send requests or ACK them. There is one selected operating mode per boot, not two independent CAN channels.'),
    ('Configuration and support', 'A valid configuration can contain a request the ECU does not support. Discovery skips requests only when unsupported status is confirmed; uncertain support is retained. Missing or invalid JSON currently blocks startup, rather than enabling the previously discussed full-supported-PID default mode.'),
    ('Timing', 'A 10 ms job interval is a desired due time. A 70 ms initial/quiet response window is a waiting rule. One request is active at a time. Neither value means every PID is guaranteed to be read every 10 ms or that every successful reply must take 70 ms.'),
    ('Integrity and status', 'LIVE means activity according to the mode. A completed file, an empty queue or an available SD card alone does not establish loss-free capture. Drop, overrun, storage and CAN-stop results must also be considered.'),
    ('Security', 'The Windows app validates signed update packages. A normal unlocked Teensy does not enforce that app policy against another programmer. A signature does not encrypt the HEX or provide automatic rollback.'),
]:
    para(text, label + ':')

doc.add_heading('Slide index', 1)
for n in range(1, 42):
    para(f'{n:02d}. {titles[n]}')

coverage = []
for n in range(1, 42):
    names = labels.LABELS[n].split('|')
    explanations = EXPLANATIONS[n].split('|')
    assert len(names) == len(explanations), (n, len(names), len(explanations))
    assert n in NOTES
    assert all(len(x.split()) >= 12 for x in explanations), n
    if n == 1:
        doc.add_page_break()
    doc.add_heading(f'Slide {n:02d} — {titles[n]}', 1)
    para(NOTES[n][0], 'Presentation line:').paragraph_format.keep_with_next = True
    para(f'{len(names)} labelled blocks. Find a block by its quoted wording; guide numbering follows the chart’s element order, which can differ from a simple top-to-bottom scan.').paragraph_format.keep_with_next = True
    for i, (name, explanation) in enumerate(zip(names, explanations), 1):
        name = ' '.join(name.split())
        p = doc.add_paragraph()
        p.paragraph_format.keep_with_next = True
        p.paragraph_format.space_before = Pt(8)
        p.paragraph_format.space_after = Pt(2)
        p.add_run(f'{n:02d}.{i:02d}  {name}').bold = True
        para(explanation)
        coverage.append({'slide': n, 'block': i, 'label': name, 'explanation': explanation})
    para(NOTES[n][1], 'Important to mention:').paragraph_format.keep_with_next = True
    p = para('; '.join(refs[n]), 'Implementation locator:')
    for run in p.runs: run.font.size = Pt(10)

doc.add_page_break()
doc.add_heading('Numbers that are easy to confuse', 1)
numbers = [
    ('32 KiB', 'Maximum accepted configuration-file size: 32,768 bytes. Parsing needs additional memory. This is not the maximum firmware size.'),
    ('256', 'Maximum configured unique OBD request entries, after JSON validation. It is not a universal count of available vehicle PIDs.'),
    ('8 ECUs', 'Capacity of the implemented ECU inventory/assembly handling. Inventory overflow makes support evidence uncertain.'),
    ('8 interrupt passes', 'Maximum repeated FIFO-service calls in one capture interrupt wrapper entry. In the bundled library, one pass removes one FIFO frame.'),
    ('8 consecutive frames', 'ISO-TP Flow Control block size before another permission is required, if more data remains. This is unrelated to the interrupt pass limit.'),
    ('10 ms', 'Minimum allowed job interval and a request-send gap policy; also separately the 0A Flow Control separation byte in this implementation. These control different activities.'),
    ('70 ms', 'Normal initial/quiet OBD reply window. Known responder completion can end earlier; pending and multi-frame handling have longer bounds.'),
    ('1 second', 'Multi-frame inactivity timeout. Separately, 1,000 ms is the timed SD flush check when diagnostic work is idle. These are not the same timer.'),
    ('10 seconds', 'Hard transaction deadline, preventing pending/assembly state from keeping one request active forever.'),
    ('3 seconds', 'Passive CAN no-traffic stop threshold. Separately, Mode 04 success feedback remains visible for three seconds.'),
    ('2 seconds', 'Mode 04 hold duration. Separately, the OLED right badge alternates every two seconds.'),
    ('250 ms', 'Deadline to observe CAN halt acknowledgement. It is not backup-battery duration or SD write/flush interval.'),
    ('2,048 and 65,536', 'Frame-record capacities of the internal fast stage and external PSRAM backlog. Actual records include metadata, not just eight data bytes.'),
    ('512 and 128', 'Up to 512 stage-to-backlog transfers per call; a separate bounded receive-processing quota is 128 records. Another separate quota pumps 128 text lines per loop.'),
    ('4,096 text slots', 'External text queue capacity, with 320-byte slots: 1.25 MiB. It is not the small SD batch buffer.'),
    ('8,192 and 4,096 bytes', 'The SD batch workspace capacity and normal write threshold. A full or final/timed partial batch can be written.'),
    ('250 MB', '250,000,000-byte log-segment cap. A new numbered file is opened when a pending write would cross the cap.'),
    ('100 ms and 16 bytes', 'Minimum interval between new OLED drawings and size of each image-data piece. These are not CAN receive or polling rates.'),
    ('512 OLED bytes', '128 × 32 pixels ÷ 8 bits per byte. A full image needs 32 pieces of 16 data bytes.'),
    ('12–32 bytes', 'MTP command-container range: 12-byte header and up to five 4-byte parameters. Actual file data has a separate transfer phase.'),
    ('18 fields', 'Current custom @UPDATE JSON reply field count. This is not a file-size limit or a number of CAN frames.'),
    ('134 baud', 'USB line-setting convention that asks the Teensy core to enter its bootloader. It is not the firmware-transfer speed.'),
    ('16 MiB', 'Update archive size bounds in the app/package contract. This does not imply 16 MiB of programmable Teensy application flash.'),
    ('16 MiB PSRAM and 1 MiB internal RAM', 'Physical memory resources in this prototype. They are split among distinct regions and uses; they are not one interchangeable flat heap.'),
]
for value, text in numbers:
    para(text, value + ':')
doc.add_heading('Terms in plain words', 1)
for term, definition in [
    ('Frame', 'One CAN-bus message with an ID, flags, a length and up to eight data bytes in this Classical CAN implementation.'),
    ('Payload', 'The actual assembled OBD message bytes after ISO-TP transport headers and padding are removed.'),
    ('Event', 'A software notice that something happened, such as a full payload arriving, a timeout or a request ending.'),
    ('Transaction', 'One request and its collection of replies, potentially from several ECUs, until completion or a waiting limit.'),
    ('PID', 'A parameter identifier within a particular OBD service. Mode plus PID and any other parameters identify the request; a PID number by itself is not always enough.'),
    ('ECU', 'An electronic control unit responding on a CAN identifier. A generic emissions OBD response set is not a complete inventory of every module in the vehicle.'),
    ('ISO-TP', 'The transport method that splits a long diagnostic message across several CAN frames and reassembles it.'),
    ('FIFO', 'A first-in, first-out queue. The oldest queued record is removed before a newer one.'),
    ('Overrun', 'The hardware could not retain incoming traffic before it was serviced; some frames may already be lost.'),
    ('Drop', 'A record could not be kept or queued. Software buffer drops and hardware overruns are different evidence of recording loss.'),
    ('Flush', 'Ask the file/storage layer to commit buffered output. It does not replace the need for enough power and a healthy SD card.'),
    ('Mount SD', 'Initialize the card and make its filesystem usable to the logger. This is distinct from exposing its files to the PC over MTP.'),
    ('MTP', 'The USB file-transfer service used to browse and copy exposed SD objects in Windows.'),
    ('Bootloader', 'The programming mechanism that receives and installs a replacement firmware image. It is separate from normal recording code.'),
    ('HEX', 'A textual encoded machine-program image used for normal Teensy programming. It is compiled firmware, not the original Arduino/C++ source.'),
    ('Manifest', 'The update package description listing target, version, firmware size/hash and signing information.'),
    ('Public/private signing keys', 'The private key signs approved releases and stays with the release owner. The public key verifies them and can be shared. Signing is not encrypting the program.'),
]:
    para(definition, term + ':')
doc.add_heading('Claims to avoid in the meeting', 1)
para('Do not claim complete J1979-DA certification, guaranteed zero frame loss at every load, all vehicle-module diagnostics, CAN FD, secure boot on a normal Teensy, proven automatic rollback, RTC wall-clock time or a validated backup-power shutdown solely from these flowcharts. Each would need an implemented design and appropriate evidence.')
para('The diagrams are descriptions of control paths. Maximum-load recording, multiple-ECU recovery, interrupted update recovery, SD failures and power-loss closure need device-level tests. A passing parser test or a successful version-only update does not prove those separate behaviors.')

path = DEST / 'SkiDrive_All_41_Slides_Presenter_Guide.docx'
doc.save(path)
assert len(coverage) == 484
manifest = {
    'guide_date': '2026-12-03',
    'firmware_version_checked': '1.2.1-dev16',
    'source_commit_checked': '49b2be6',
    'chart': str(diagram.relative_to(ROOT)),
    'chart_sha256': hashlib.sha256(diagram.read_bytes()).hexdigest(),
    'slide_count': 41,
    'labelled_block_count': len(coverage),
    'coverage': coverage,
}
(DEST / 'block-coverage.json').write_text(json.dumps(manifest, ensure_ascii=False, indent=2) + '\n', encoding='utf-8')
print(json.dumps({'document': str(path), 'slides': 41, 'blocks': len(coverage), 'words': sum(len(x['explanation'].split()) for x in coverage)}))

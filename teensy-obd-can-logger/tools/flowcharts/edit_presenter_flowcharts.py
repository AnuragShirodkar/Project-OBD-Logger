"""Edit labels in the user's PDF without regenerating the graph or its routes.

Requires PyMuPDF. The reviewed Canva snapshot supplies existing element bounds;
the PDF remains the source of page geometry, graphics, extra notes and arrows.
Run from the project root. Snapshot and dependency caches stay under build/.
"""
import hashlib
import json
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[3]
PROJECT = ROOT / 'teensy-obd-can-logger'
CACHE = PROJECT / 'build/flowchart-edit-dec02'
sys.path.insert(0, str(CACHE / 'python-deps'))
import pymupdf as fitz

SOURCE = ROOT / 'teensy-obd-sd-logger/docs/SkiDrive — Complete Firmware Code Flowcharts.pdf'
OUTPUT = PROJECT / 'output/pdf/SkiDrive_Flowcharts_Clear_Wording.pdf'
RECORD = PROJECT / 'docs/flowcharts/presenter-revision-2026-12-02'

# One replacement per existing labelled shape, in the source element order.
# No nodes are added, removed or repositioned. Technical originals are retained
# in the audit so shortening a label never loses its implementation reference.
LABELS = {
1: '''Power on or restart|Start the device ID and timer|Read SD card and settings|Settings, timer, memory\nand log file ready?|Set up CAN1; enter main loop|Which mode is selected?|OBD: find supported requests;\nsend requests and collect replies|CAN: listen and record\nreceived frames|Handle buffers, SD, display,\nUSB and fault checks|Stop requested, time up,\nno traffic or fault?|Stop capture; save queued\ndata and close the file|Allow SD access over USB;\nrestart to record again''',
2: '''After RAM starts, run the\nearly startup function|Read the hardware serial;\nbuild the device ID and USB name|Turn on the GPT2 timer clock|Timer available and\nclock correct?|Reset the hardware timer|Did reset finish\nbefore the limit?|Set clock divider; clear flags;\nset timestamp starting point|Start timer: one tick per microsecond|Timer ready;\ncontinue startup|Timer failed;\nCAN will stay disabled|Read timestamps during\nnormal code and interrupts''',
3: '''Start timer, serial,\nbutton and USB file service|Check for OLED; start it if found;\ncontinue if missing|SD card starts\nsuccessfully?|Read SD space; check\nCONFIG and LOGS folders|Use CONFIG/config.json;\notherwise try root config.json|Settings file present\nand within size limit?|Calculate file fingerprint; read\nJSON; check format and extra data|Are the JSON\nand settings valid?|Accept mode/settings;\ncreate log file and header|Record configuration error;\nblock startup and save reason|SD unavailable:\nsettings and log cannot load|Continue to memory\nand CAN startup''',
4: '''Reset settings to\ndefault values|JSON object with\nversion 1 or 2?|Valid operating_mode\nfor version 2?|Choose mode; CAN default\nstartup delay is zero|Check that each setting\nis allowed for this mode|Setting names, bitrate\nand timings valid?|CAN mode selected?|Accept CAN settings;\nno OBD requests|Continue checking OBD\naddresses and requests|Reject settings;\nreport the reason''',
5: '''Continue checking OBD settings|Check 11/29-bit format;\napply default CAN addresses|CAN IDs and address\ncombination valid?|Timings valid and\n1–256 requests?|Check each entry: request\nand interval_ms only|Request bytes, mode\nand interval valid?|Is this request\nalready in the list?|Store request;\nincrease request count|More requests\nto check?|Accept OBD settings|Reject the entire configuration''',
6: '''After settings and file setup|Settings valid but\nhardware timer failed?|Record timer fault;\nblock startup|Settings still valid?|Allocate capture and\nlog buffers in external RAM|Are both buffers\nin external RAM?|Prepare receive and\nlog queues|Free buffers; record RAM\nerror and block startup|Settings valid and\nSD log ready?|Set CAN addresses and\nresponse timeout; start CAN1|Remember startup time;\ncontinue in main loop|If settings or SD failed,\nbegin safe closure|Enter main loop''',
7: '''Start next main-loop pass|Read timer; measure loop delay;\nmove newly captured frames|Check button and USB commands;\nupdate serial output and OLED|Recording already\nfinished?|Handle USB communication;\nreturn to next loop|With valid settings,\nprocess captured frames|If settings valid and not stopping,\ncheck faults and run CAN or OBD|Stopping, receive queues\nempty and final summary\nnot yet written?|Write final summary;\nrecord queues drained|Process up to 128 lines;\nhandle serial and USB|After 1 s, if no request active,\nwrite and flush pending data|Once stopping and queues empty,\nfinish CAN stop checks, save file\nand allow SD access|Return to next loop pass''',
8: '''CAN1 receive interrupt|Read timers; count\nthis interrupt|CAN receive\noverflow flagged?|If capturing, count overrun;\nsave first details; clear flag|Run CAN library interrupt;\nhandle each received frame|Is frame capture\nenabled?|Timestamp and number frame;\nupdate CAN activity;\ncount any overrun|Queue frame in fast RAM;\ncount full-queue failures|More frames pending\nand fewer than 8 passes?|Update worst interrupt time,\npass count and timer checks|Return from interrupt''',
9: '''Move newly captured frames|Below 512 moves, with\na frame waiting and space\nin the larger buffer?|Copy frame to external RAM;\nrepeat up to 512 times|Record buffer peak;\nstart limited frame processing|CAN mode?|Check CAN ID/length; create ASC\nline; record invalid-frame fault|OBD: log matching receive IDs,\nincluding remote frames;\nexclude other IDs|Count processed frame;\nflag any hardware overrun|OBD, not stopping\nand not a remote frame?|Pass frame and its captured\ntime to response handling|Report new dropped frames;\nmark receive loss as a fault|Return to fault checks''',
10: '''CAN mode after fault checks|Did user request\na stop?|Stop recording at user request|Not recording and\nstartup delay passed?|Set recording start time;\nenable frame capture|Recording time limit\nreached?|Stop: configured time is over|No received traffic\nfor more than 3 seconds?|Disable capture safely;\nstop for no traffic|Wait or continue; update\nsummary once per second|Handle logs and USB;\nreturn to next loop''',
11: '''OBD control in main loop|Check stop; update response\ntimers only after receive\nqueues are empty|Current request\ntransaction ended?|Any hardware transmission\nstill pending?|Stop: transmission\nnot confirmed|If discovering and not stopping,\nfinish this discovery request|Not recording/stopping,\nand startup delay passed?|Start discovery once|Still discovering\nsupported requests?|When allowed, send the next\nsupported-PID map request|Discovery finished: list ECUs,\nfilter requests and identify\nexpected responders|Return to OBD polling\nor next loop''',
12: '''Reset supported-PID scan|Build next support-map request;\nMode 02 uses freeze frame 00|Register responding ECU;\nflag overflow if inventory full|Positive reply matches\nthe requested support map?|Combine 32 support bits;\nmark this range as known|When request ends,\ncheck whether retry is needed|First attempt and\nexpected map missing?|Retry this request once|Below range E0 and\nanother range advertised?|Move to next 32-ID range|Start next OBD service\nfrom its first range|All four services\nchecked?|Finish discovery;\nuse collected support evidence''',
13: '''Check each configured request|Support unknown, no map,\nscan unfinished or\nECU list overflowed?|Keep request when uncertain|Check each ECU's\nsupport-map evidence|Does any ECU support\nthis identifier?|Do all known ECUs\nconfirm no support?|Skip request;\nrecord unsupported reason|Record keep/skip reasons\nand final request counts|Any requests\nstill enabled?|Stop: no enabled requests|Start polling schedule\nand contact timer|Before sending, list the ECUs\nknown to support the request''',
14: '''OBD polling active|Two connection probes\nmissed?|Stop: ECU connection lost|User stop or\nrecording time limit?|Stop when current request\nfinishes; otherwise wait|No active request, receive\nqueues empty and gap elapsed?|Connection probe\nneeded?|Send connection check: 01 00|Mode 04 clear\nrequest queued?|List target ECUs;\nsend the clear request|Choose next due request fairly;\nrecord missed polling periods|Send chosen request;\ncount only successful submission|If submission fails,\nstop recording|Update summary when due;\nhandle common tasks; next loop''',
15: '''Start an OBD request|Mode, settings and\nminimum send gap ready?|Identify expected ECUs;\nremember request for the log|Request engine ready\nto start?|Reset request state; build\none padded CAN frame|OBD sender ready,\nSD good and no fault?|Briefly pause interrupts;\nfind a free TX slot and submit|Exactly one frame\naccepted for sending?|Log TX; mark request active;\nstart minimum-gap timer|Request started;\nwait for ECU replies|Return failure;\ncaller stops if required''',
16: '''Handle received OBD frame\nusing its captured time|Request active, time valid,\nCAN ID and length accepted?|Single-frame length valid\nand reply matches request?|Update reply time; find ECU;\ncopy complete payload|Handle assembled response|First-frame length valid\nand reply matches request?|Store total length and first\n6 bytes; reset sequence\nand block counters|Begin assembly; send\npermission for more frames|Consecutive frame: continue\nthat ECU's response|Ignore unrelated frame; report\nrecognized malformed response|Which ISO-TP\nframe type?''',
17: '''Handle consecutive frame|Is this ECU building\na response?|Frame number and\nlength correct?|Copy bytes; advance sequence\nnumber and refresh reply time|Response fully\nassembled?|After 8 frames, send another\nFlow Control permission|Finish assembly;\nprepare response validation|Does response match\nthe current request?|Check known data\nlength and values|Response data\ninvalid?|Log invalid payload;\ndo not mark ECU complete|Negative response\nstarting with 7F?|78: ECU still processing;\nother negative reply: complete|Positive response:\nmark ECU complete and log it|Continue collecting replies\nfor the current request''',
18: '''Check assembled matching reply|Payload missing\nor empty?|Negative reply\nor clear acknowledgement?|Require 3 bytes for negative;\n1 byte for clear acknowledgement|Known definition for\nservice 41/42/46/49?|Definition not reviewed;\nretain raw data|Supported-ID\nbitmap reply?|Check bitmap length; reject\nreserved continuation at E0|Live or freeze-frame\nresponse: 41/42?|Check expected PID data length\nand response header|VIN response\n49 02?|Check 20-byte response, count 1\nand valid 17-character VIN|Return checked result,\nwrong length or invalid value|Reject wrong length''',
19: '''Check active request timers|Expire multi-frame replies\nafter 1 s without a frame|Check whether any ECU is\nstill assembling or pending|All expected ECUs done\nand none still waiting?|Finish completed request|10 seconds since\nrequest started?|Record deadline for ECUs\nstill pending or assembling|Reply window passed\nand no ECU still waiting?|Finish request; report\nmissing or absent replies|Mark request inactive;\nannounce request end|Main loop checks whether\nhardware TX is still pending|Otherwise keep waiting;\nreturn to next loop''',
20: '''Handle request/response event|Does event include\nresponse bytes?|Refresh ECU contact;\nclear missed-probe count|Use timeout/end events\nto update probe status|Update Mode 04 feedback\nif a clear request is active|Is this a\npayload event?|Log request and full response;\nidentify invalid data layout|Log timeout/end context\nand route status message|During discovery, register ECU;\nstore valid positive support map|Explain negative response;\nshow readiness for matching\npositive replies|When request ends/cancels,\nnotify main loop|Return; main loop selects\nprobe or next request''',
21: '''Check button in valid OBD mode|Filter button bounce;\nrequire release; measure hold|Armed button held\nfor at least 2 seconds?|Recording active and\nclear request allowed?|Queue Mode 04; show waiting;\nrecord button action|Record ignored press;\nsend nothing|After priority probes,\nlist the expected target ECUs|Start feedback and send 04;\nstop if submission fails|Collect replies and\nupdate each ECU's result|All target ECUs replied\n44, with no failure?|Clear confirmed; show\nsuccess for 3 seconds|Clear not confirmed; show\nfailure for 900 ms|Return; expire feedback;\nrelease button before\nanother clear request''',
22: '''Create frame, response\nor event log text|Status event or\ndirect log text?|Stopping or event\nthat must be saved?|Queue serial-only note\nwhen space permits|Queue log text; report\ntext-queue overflow|Process up to 128 log\nlines per loop pass|Would next line exceed\nthe 8192-byte batch?|Rotate file if needed;\nwrite current batch|Append line; copy to serial;\nremove it from queue|Batch reached\n4096 bytes?|Write batch; update SD space,\nwrite time and error counts|Return; timed/final flush\nwrites remaining partial batch''',
23: '''Write pending log batch|SD ready, data waiting,\nand file cap would be exceeded?|Keep current log segment|Add CAN closing marker\nif required|Closing marker and\nflush successful?|Close file; find next\nunused numbered filename|New file and\nheader written?|Announce new file; preserve\nreceive queues and time origin|Write batch; update SD usage|Record failure; mark\nSD unavailable and log fault|Return to main loop\nand stop/error handling''',
24: '''Stop recording with a reason|Startup failure already\nrequested safe closure|Already stopping\nor finished?|Ignore repeated stop request|Finish schedule; cancel clear\nand response handling;\nprevent new requests|Disable capture safely;\nrecord pending FIFO state;\nstop CAN hardware|Mark stopping; save\nreason and capture boundary|Drain receive buffers;\nwrite final health summary|Final summary done\nand text queue empty?|Write final batch/footer;\nflush, check and close file|Record clean/failed result;\nmark recording finished|If SD mounted, expose files\nand refresh USB view|Report saved or failed;\nkeep USB active; no auto-restart''',
25: '''Read USB serial commands|Read limited bytes;\nassemble case-sensitive command|Complete line with\nno buffer overflow?|Which command?|stop / close:\nrequest recording stop|device_info / update_status:\nreply with device status JSON|prepare_update: stop and save\nwhen allowed; reply with state|Ignore unknown/oversized line;\nreset command buffer|Updater waits for safe closure;\nuse separate recovery\nif preparation fails|Enter bootloader;\nexternal loader installs firmware|After restart, app checks\nsame device ID and new version|Return to command handling\nand main loop''',
26: '''Update the display|Advance clear-result timers|OLED available?|Return; keep logging active|If sending a frame, send\none 16-byte chunk and return|First draw or\n100 ms since last draw?|Check recent replies, connection\nloss, faults and line animation|Choose LIVE, WAIT or ERROR|Choose main message\nusing status priority|Draw startup/normal screen;\nsend OLED setup commands''',
27: '''Draw the next OLED screen|Clear image; set text style;\nestimate SD space used|First 1.5 seconds\nand no fault?|Show SkiDrive and device number|Show mode, activity and\nright badge with equal spacing|Show main message and bottom\nline; move or hold the pulse|Select the full\nSSD1306 display area|OLED command\nsent successfully?|Start sending screen image\nin 16-byte pieces|Piece sent\nsuccessfully?|Continue until all 512 bytes\nare sent; allow next screen|Disable OLED; report failure\nover serial; keep logging''',
28: '''Handle positive response|Exactly 41 01\nplus 4 data bytes?|No readiness decoding;\nkeep raw response in the log|Read bytes A–D;\nextract warning lamp and DTC count|Read monitor support\nand completion bits|Compression-ignition\nengine bit set?|Use diesel monitor names\nand reserved-bit checks|Use spark-ignition monitor names\nand reserved-bit checks|For each valid monitor, show\nnot supported, complete or incomplete|Any reserved\nbits set?|Log readiness warning;\npreserve original response|Explain readiness result;\nreturn to event handling''',
29: '''Start USB file service|Start 20 Hz metadata service\nuntil main loop takes over|Main USB loop stops\nthe temporary timer|Log safely closed\nand SD card mounted?|Keep SD files hidden\nwhile recording|Expose SD once;\nrefresh Windows file view|For requested file lists,\ncheck each file and parent folder|Valid named folders\nand no hidden system item?|Include file in\nUSB file list|Exclude hidden\nor invalid entry|Allow standard USB\nfile and property operations|Continue USB service;\nrestart required to record again''',
30: '''Check USB file-service requests|USB data packet\navailable?|Valid 12–32-byte\ncommand packet?|Copy command and transaction ID;\nrelease received packet|Which operation\nwas requested?|Read device, session\nor storage information|Upload, download, delete,\nformat, move or copy files|Read or change\ndevice/file properties|Report operation\nnot supported|Build response; send it\nwhen USB is ready|After format succeeds,\nnotify host to refresh device|Update USB status;\nservice file storage|Return to main loop|Release malformed packet;\nreturn the appropriate\nerror response''',
31: '''Computer requests file operation|Upload, read\nor change files?|For upload, read destination\nand file details;\ncreate file reference|Receive limited-size pieces;\nwrite them to storage|For reading, locate file;\napply requested range|Send file header and\ndata pieces over USB|Packet, USB and\nstorage operations OK?|Finish transfer;\nupdate file information|Return file-operation, storage\nor partial-deletion error|Delete, format, move or copy;\ntranslate storage result|Return result; handle\nnotifications and storage''',
32: '''Check logger health|Read up to 8 CAN error reports;\nrecord real error flags/counts|Hardware overrun\nor CAN bus-off?|Mark logging fault;\npreserve first overrun details|Logging fault\nor SD unavailable?|Stop: logging or CAN failure|Continue mode control;\nnot every invalid/negative\nreply requires a stop|When due or stopping, record\nhealth and per-request counts|Handle logs, USB\nand display''',
33: '''Helper function exists in code|Does current firmware\nactually call it?|Follow that function's\nactive flowchart|Which unused\nhelper group?|Date conversion\nand general log-header tools|General request, response,\nvalue and fault-code formatting|Old stop-button\nand LED feedback helpers|Present but inactive;\nnot an enabled product feature''',
34: '''Early startup after\nRAM initialization|Read serial from\nhardware fuse bits|Build SkiDrive_<serial>\nin the API name buffer|Set USB device name\nbefore Windows detects it|Report product, hardware\nprofile and full firmware version|Is the numeric\nserial needed?|Accept SkiDrive_ or old OBD_;\nrequire digits after prefix|Valid numeric\nserial suffix?|Use serial in filenames\nand short startup ID|Reject invalid filename ID;\nshow unknown marker|Hardware number stays stable;\nname/version labels may change''',
35: '''Stop requested or\nstartup failed|Stop check not\nyet started?|Keep existing\nstop-check state|Was CAN hardware\nstarted?|Mark CAN stopped\nimmediately|Request CAN halt;\nstart acknowledgement timer|Has CAN confirmed\nthat it stopped?|Mark stopped;\nlog CAN_STOPPED|Still no confirmation\nafter 250 ms?|Latch stop failure and log\nCAN_STOP_FAILED|Continue saving and USB tasks;\ncheck again while waiting|Stop check finished\nand queues empty?|Check data integrity;\nwrite footer, flush and close|Clean save: ready for update;\nany failed check: update blocked''',
36: '''Reply to device_info,\nupdate_status or prepare_update|Choose state from stopping,\nfinished and clean-save flags|Collect device details,\nhardware profile and counters|Required data and\noutput buffer available?|Safely escape stop-reason text\nin a limited-size buffer|Does the entire\nreason fit?|Build all 18 JSON fields;\nadd @UPDATE prefix and newline|Does complete reply\nfit the output buffer?|Queue complete reply\nfor USB serial output|Report reply-format error;\ndo not send partial JSON|Return to main loop;\nno firmware is written here''',
37: '''A new normal OLED screen is due|Has badge switching\nalready started?|Start timer;\nshow firmware version first|Count elapsed 2-second\nperiods|Has a full\n2 seconds passed?|Advance timer; switch badge\nfor each odd number of periods|Show firmware\nversion now?|Right badge: V1.2.1|Right badge: estimated SD usage|Draw mode, activity\nand selected right badge|Draw main message and\nmoving or stopped bottom line|Send screen image\nin 16-byte pieces''',
38: '''User chooses one .skfw file|Package, size limits\nand manifest valid?|Signed release package,\nnot a software template?|Does app already\ntrust this signing key?|Is manifest signature\nvalid with trusted key?|Firmware size, hash, HEX\nchecksums and addresses valid?|Approved normal-hardware\ntarget and allowed version?|Accept package; still require\nlive device preparation|Reject installation;\nexplain the failed check|Do not start programming until\npackage and device checks pass''',
39: '''App verifies package;\nselects compatible normal logger|Confirm USB-only, stable power\nand completed SD transfers|Read device details; remember\nits ID and target version|Send prepare_update;\nlogger stops and saves|Fresh status says\nsafely ready?|While preparing, retry status\nchecks until time limit|Failure or timeout:\nstop normal installation|Once ready, request bootloader\nat 134 baud; close serial port|Wait for bootloader; run hidden\nloader with verified firmware|After restart, same ID,\nhardware profile and\nexpected firmware version?|Report verified\nupdate success|Report failed verification;\nuse controlled recovery''',
40: '''Normal update failed or\nold firmware cannot prepare|Stop installer; keep CAN\ndisconnected and USB stable|Does logger reply\nwith identity/status?|Save actual ID/version\nand closure/fault evidence|Identify physical unit\nfrom its service record|Approved compatible\nservice firmware\nauthorized by operator?|Enter service bootloader or\nbriefly press Program button|Confirm one intended bootloader;\ninstall verified firmware|After restart, ID,\nhardware and version\nverified?|Record successful\nservice recovery|Stop; report incomplete\nrecovery and seek support''',
41: '''Owner requests a bench build\nor version-update test|Review changes; set full version\nand short OLED version|Compile approved normal-Teensy\nfirmware with serial and MTP|Built image matches\nintended source changes?|Record hardware, version,\nHEX size/hash and source commit|Sign exact manifest\nwith retained private test key|Build four-file .skfw; test\nsignature, format, firmware\nand invalid-package rejection|Share .skfw; app trusts public\nkey through a separate channel|Install and check device ID,\nfirmware version and OLED|Actual device test\nconfirmed?|Record verified result\nand remaining limits|Stop release or clearly mark\ndevice testing as pending'''
}

# Keep presentation labels short enough for the user's unchanged box sizes.
SHORTER = {
'Start the device ID and timer':'Start ID and timer',
'OBD: find supported requests;\nsend requests and collect replies':'OBD: find support; send\nrequests and collect replies',
'Check for OLED; start it if found;\ncontinue if missing':'Start OLED if found;\ncontinue if missing',
'Store request;\nincrease request count':'Store and count request',
'Reject the entire configuration':'Reject all settings',
'Read timer; measure loop delay;\nmove newly captured frames':'Read timer; check loop delay;\nmove received frames',
'Check button and USB commands;\nupdate serial output and OLED':'Check button/commands;\nupdate serial and OLED',
'If settings valid and not stopping,\ncheck faults and run CAN or OBD':'If ready and not stopping,\ncheck faults; run CAN/OBD',
'After 1 s, if no request active,\nwrite and flush pending data':'After 1 s, no request:\nflush pending data',
'Recording already\nfinished?':'Run finished?',
'OBD: log matching receive IDs,\nincluding remote frames;\nexclude other IDs':'OBD: log matching IDs\nand remote frames;\nexclude other IDs',
'Check stop; update response\ntimers only after receive\nqueues are empty':'Check stop; update reply\ntimers only when receive\nqueues are empty',
'If discovering and not stopping,\nfinish this discovery request':'If scan active, finish\nits request unless stopping',
'Discovery finished: list ECUs,\nfilter requests and identify\nexpected responders':'List ECUs; filter requests;\nidentify expected ECUs',
'When request ends,\ncheck whether retry is needed':'At request end,\ncheck retry conditions',
'Start next OBD service\nfrom its first range':'Start next service at range 00',
'Keep request when uncertain':'Keep if uncertain',
'Skip request;\nrecord unsupported reason':'Skip; log no support',
'Stop: ECU connection lost':'Stop: ECU link lost',
'Send chosen request;\ncount only successful submission':'Send request; count\nonly accepted submissions',
'Briefly pause interrupts;\nfind a free TX slot and submit':'Pause interrupts briefly;\nsubmit in free TX slot',
'Finish assembly;\nprepare response validation':'Finish assembly;\nprepare validation',
'Check known data\nlength and values':'Check data format/value',
'Check expected PID data length\nand response header':'Check PID length\nand response header',
'Check 20-byte response, count 1\nand valid 17-character VIN':'Check 20 bytes, count 1,\nand 17-character VIN',
'Check whether any ECU is\nstill assembling or pending':'Any ECU assembling\nor pending: keep waiting',
'Mark request inactive;\nannounce request end':'Mark request ended',
'When request ends/cancels,\nnotify main loop':'On end, notify main loop',
'Process up to 128 log\nlines per loop pass':'Process up to 128 log lines',
'Add CAN closing marker\nif required':'Add CAN footer if needed',
'Record failure; mark\nSD unavailable and log fault':'Record SD failure;\nmark logging fault',
'Mark stopping; save\nreason and capture boundary':'Mark stopping; save\nreason and boundary',
'Read limited bytes;\nassemble case-sensitive command':'Build command from\na limited number of bytes',
'stop / close:\nrequest recording stop':'stop / close: request stop',
'device_info / update_status:\nreply with device status JSON':'device_info / update_status:\nreply with status JSON',
'Show SkiDrive and device number':'Show SkiDrive and ID',
'Show main message and bottom\nline; move or hold the pulse':'Show status and bottom line;\nmove or hold pulse',
'Read bytes A–D;\nextract warning lamp and DTC count':'Read A/B/C/D; extract\nlamp and fault-code count',
'Read monitor support\nand completion bits':'Read support/completion bits',
'Use spark-ignition monitor names\nand reserved-bit checks':'Use spark monitor names\nand reserved-bit checks',
'For each valid monitor, show\nnot supported, complete or incomplete':'Show monitor state: N/A,\ncomplete or incomplete',
'For requested file lists,\ncheck each file and parent folder':'Check listed file\nand its parent folders',
'Exclude hidden\nor invalid entry':'Skip hidden/invalid files',
'Allow standard USB\nfile and property operations':'Allow USB file access\nand property changes',
'Copy command and transaction ID;\nrelease received packet':'Copy command/ID;\nrelease input packet',
'Read device, session\nor storage information':'Read device/storage details',
'Read serial from\nhardware fuse bits':'Read hardware fuse serial',
'Keep existing\nstop-check state':'Keep stop-check state',
'Mark CAN stopped\nimmediately':'Mark CAN stopped',
'Mark stopped;\nlog CAN_STOPPED':'Log CAN_STOPPED',
'Continue saving and USB tasks;\ncheck again while waiting':'Keep saving and USB active;\ncheck stop while waiting',
'Check data integrity;\nwrite footer, flush and close':'Check saved data;\nwrite footer, flush, close',
'Once ready, request bootloader\nat 134 baud; close serial port':'When ready: 134-baud\ntrigger; close serial port',
'Review changes; set full version\nand short OLED version':'Review changes; set version\nand OLED version label',
}
for page_number, labels in LABELS.items():
    LABELS[page_number] = '|'.join(SHORTER.get(label,label) for label in labels.split('|'))


def norm(text):
    return re.sub(r'-\s+', '-', ' '.join(text.split()))


def main():
    snapshot = json.loads((RECORD / 'source-text-bounds.json').read_text(encoding='utf-8'))
    pages = snapshot['design_content']['pages']
    doc = fitz.open(SOURCE)
    assert len(doc) == len(pages) == 41
    audit = []
    errors = []
    fontfile = 'C:/Windows/Fonts/arial.ttf'
    font = fitz.Font(fontfile=fontfile)
    for number, (page, source_page) in enumerate(zip(doc, pages), 1):
        elements = [e for e in source_page['elements'] if e.get('textContents')]
        replacements = LABELS[number].split('|')
        assert len(elements) == len(replacements), (number, len(elements), len(replacements))
        sx = page.rect.width / source_page['dimensions']['width']
        sy = page.rect.height / source_page['dimensions']['height']
        pending = []
        for element, new in zip(elements, replacements):
            old = '\n'.join(''.join(r['characters'] for r in c['textRegions']) for c in element['textContents'])
            if norm(old) == norm(new):
                continue
            bounds = fitz.Rect(element['left']*sx, element['top']*sy,
                               (element['left']+element['width'])*sx,
                               (element['top']+element['height'])*sy)
            # Never erase user additions or content from a mismatching object.
            spans = [s for b in page.get_text('dict', clip=bounds)['blocks'] if b['type']==0
                     for line in b['lines'] for s in line['spans']]
            # Some branch labels touch a diamond's bounding rectangle. Keep
            # those labels; only select spans belonging to this node's text.
            spans = [s for s in spans if norm(s['text']) in norm(old)
                     and (len(s['text'].strip())>1 or s['text'].strip() in old.split())]
            found = ' '.join(s['text'] for s in spans)
            if norm(found) != norm(old):
                errors.append(dict(page=number,kind='mismatch',old=old,found=found));continue
            assert spans, (number, old)
            size = min(s['size'] for s in spans)
            color_int = spans[0]['color']
            color = tuple(((color_int >> shift)&255)/255 for shift in (16,8,0))
            # Select source text only; do not redact graphic strokes or images.
            for span in spans:
                page.add_redact_annot(fitz.Rect(span['bbox']), fill=False, cross_out=False)
            pending.append((bounds, old, new, size, color))
        page.apply_redactions(images=0, graphics=0, text=0)
        page.insert_font(fontname='PresenterArial', fontfile=fontfile)
        for bounds, old, new, size, color in pending:
            # Use the original font size; wrap within the unchanged box.
            # Fail instead of silently shrinking text or growing the box.
            lines = []
            width = bounds.width-4
            for paragraph in new.split('\n'):
                current = ''
                for word in paragraph.split():
                    trial = (current+' '+word).strip()
                    if font.text_length(trial, fontsize=size) <= width:
                        current = trial
                    else:
                        if not current:
                            raise ValueError(f'Word too wide p{number}: {word}')
                        lines.append(current); current = word
                if current: lines.append(current)
            lineheight = size*1.15
            height = (len(lines)-1)*lineheight+size*(font.ascender-font.descender)
            if height > bounds.height-2:
                errors.append(dict(page=number,kind='fit',new=new,old=old,height=height,available=bounds.height-2));continue
            y = bounds.y0+(bounds.height-height)/2+size*font.ascender
            for line in lines:
                x = bounds.x0+(bounds.width-font.text_length(line, fontsize=size))/2
                page.insert_text((x,y),line,fontname='PresenterArial',fontsize=size,color=color)
                y += lineheight
            audit.append(dict(page=number,old=old,new=new,font_size=size,bounds=list(bounds)))
    if errors:
        (CACHE/'edit-issues.json').write_text(json.dumps(errors,ensure_ascii=False,indent=2),encoding='utf-8')
        print(json.dumps(errors,ensure_ascii=False));raise SystemExit(1)
    # Arial has duplicate glyph aliases for space, hyphen and semicolon.
    # Supply an exact Unicode map for the new text so Canva imports ordinary
    # spaces/punctuation instead of NBSP, soft hyphen or Greek question mark.
    characters=set(''.join(x['new'] for x in audit)) - {'\n'}
    mapping={}
    for character in sorted(characters,key=lambda c:(ord(c)>127,ord(c))):
        mapping.setdefault(font.has_glyph(ord(character)),ord(character))
    lines=['/CIDInit /ProcSet findresource begin','12 dict begin','begincmap',
           '/CIDSystemInfo << /Registry (Adobe) /Ordering (UCS) /Supplement 0 >> def',
           '/CMapName /PresenterText-UCS def','/CMapType 2 def',
           '1 begincodespacerange','<0000> <FFFF>','endcodespacerange']
    entries=sorted(mapping.items())
    for start in range(0,len(entries),100):
        block=entries[start:start+100];lines.append(f'{len(block)} beginbfchar')
        lines.extend(f'<{glyph:04X}> <{codepoint:04X}>' for glyph,codepoint in block)
        lines.append('endbfchar')
    lines.extend(['endcmap','CMapName currentdict /CMap defineresource pop','end','end'])
    cmap='\n'.join(lines).encode('ascii')
    font_xrefs={font[0] for page in doc for font in page.get_fonts() if font[4]=='PresenterArial'}
    for xref in font_xrefs:
        target=int(doc.xref_get_key(xref,'ToUnicode')[1].split()[0])
        doc.update_stream(target,cmap)
    OUTPUT.parent.mkdir(parents=True,exist_ok=True)
    RECORD.mkdir(parents=True,exist_ok=True)
    doc.set_metadata(dict(title='SkiDrive - Complete Firmware Flowcharts - Clear Wording',
                          author='Skillicon Technologies',subject='Existing layout and connector routes preserved; clearer presenter labels'))
    doc.save(OUTPUT, garbage=4, deflate=True)
    report=dict(source=str(SOURCE.relative_to(ROOT)),source_sha256=hashlib.sha256(SOURCE.read_bytes()).hexdigest(),
                output=str(OUTPUT.relative_to(ROOT)),page_count=len(doc),changed_labels=len(audit),labels=audit,
                method='Text-only redaction and replacement; original graphics and connector paths retained')
    (RECORD/'wording-changes.json').write_text(json.dumps(report,ensure_ascii=False,indent=2)+'\n',encoding='utf-8')
    print(json.dumps({k:v for k,v in report.items() if k!='labels'},ensure_ascii=False))


if __name__=='__main__':
    main()

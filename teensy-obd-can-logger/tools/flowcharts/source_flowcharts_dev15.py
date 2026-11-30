"""Reviewed dev15 OBD/CAN atlas; retain the immutable dev9 atlas as a baseline."""
import copy
import hashlib
import json
import pathlib
import re
import subprocess

ROOT=pathlib.Path(__file__).resolve().parents[2]
SRC=ROOT/'TeensyOBDSDLogger'
OUT=ROOT/'docs/flowcharts/dev15'
BASE=json.loads((ROOT/'docs/flowcharts/dev9/flowcharts.source.json').read_text())
PAGES=copy.deepcopy(BASE['pages'])
CHANGED={'TeensyOBDSDLogger.ino','ProductIdentity.h','StoragePaths.h','usb_identity.c'}
for item in BASE['source_files']:
    if pathlib.Path(item['file']).name not in CHANGED:
        assert hashlib.sha256((ROOT/item['file']).read_bytes()).hexdigest()==item['sha256'],item['file']


def nodes(page, updates):
    for n in PAGES[page-1]['nodes']:
        if n['id'] in updates:n['label']=updates[n['id']]


def notes(page, text):
    PAGES[page-1]['notes']=text


def chart(title, refs, details, ns, es):
    PAGES.append(dict(number=len(PAGES)+1,title=title,refs=refs,notes=details,
                      nodes=[dict(id=a,kind=b,label=c) for a,b,c in ns],
                      edges=[dict(source=a,target=b,label=c) for a,b,c in es]))


notes(1,[
 'Source snapshot: 1.2.1-dev15, not a claim that this candidate is installed. The user reported dev14 working; dev15 app installation and OLED confirmation remain pending.',
 'One mode per boot: OBD polling OR passive Classical CAN capture. Dev9 already included both; this new atlas retains the complete paths and updates their common services.',
 'The CAN interrupt runs independently. Stop fixes now require hardware freeze plus software queue drain and final SD checks before clean readiness.',
 'Pages 1-37 cover firmware runtime. Pages 38-41 describe external package/app/service processes and known test evidence; they are not an in-device flash installer.'
])
notes(2,[
 'Numeric serial = HW_OCOTP_MAC0 & 0xFFFFFF. Both public API ID and USB name now use SkiDrive_<number>. Dev11 renamed the old OBD_ prefix without changing the numeric fuse value.',
 'ProductIdentity declares SKIDRIVE_T41_PROTO_A for this known normal prototype. It is not physical PCB/security autodetection. Full version is 1.2.1-dev15; compact badge V1.2.1.',
 'GPT2 requires the undivided 24 MHz crystal PERCLK, a free timer, and a software reset clearing within 100,000 polls. PR=23 gives 1 MHz; timer IRQ stays disabled.',
 'A 64-bit extension uses unsigned GPT2 deltas; sampling must occur within each roughly 71-minute wrap. OBD scheduling and trace milliseconds still use millis().'
])
nodes(2,{'b':'Read 24-bit fuse serial; build SkiDrive API ID and USB descriptor'})
notes(7,[
 'CAN interrupts can run between loop operations. After transferCapture and pollStop, poll CanStopGuard before console/OLED and the finished shortcut.',
 'Freeze acknowledged -> CAN_STOPPED. No acknowledgement after 250 ms -> loggingFault and CAN_STOP_FAILED. Polling is bounded and does not busy-wait USB.',
 'Transfer at most 512 records per call; decode at most 128 while logCount < capacity-512. Up to eight CAN error snapshots are processed in the healthy control branch.',
 'Final closure additionally waits for the stop guard to settle. Clean means the guard is safe and all recording-integrity checks pass. Finished mode keeps USB/MTP/OLED alive without auto-resume.'
])
nodes(7,{'c':'pollStop; poll CAN stop guard; console and OLED service',
 'l':'When closing, summary done, log queue empty and CAN stop settled: close and classify'})
notes(11,[
 'CAN capture/ACK capability is enabled in OBD setup; requests wait for configured startup delay. Early stop invokes stopRun; tick only follows a drained receive backlog.',
 'Pending TX at transaction end now records TX_UNCONFIRMED and stops communication safely. No response or ACK is invented, and there is no RX reset-and-continue.',
 'An unconfirmed request alone is not an SD-integrity fault. Hardware stop acknowledgement, queue drain and final SD checks still gate ready; real faults remain latched.',
 'Discovery uses modes 01/02 frame 00/06/09. Request gates remain idle diagnostics, no captured backlog and at least 10 ms since the last accepted request.',
 'After discovery: inventory and conservative support filtering, then fair polling. No enabled jobs stops; no ECU observed keeps support unknown rather than proving unsupported.'
])
nodes(11,{'e':'stopRun; record TX_UNCONFIRMED; freeze and save without claiming ECU success'})
notes(23,[
 'StoragePaths accepts SkiDrive_<digits> and legacy OBD_<digits> for numeric extraction. It rejects empty/non-digit IDs; the firmware emits only the new SkiDrive identity.',
 'Indices 1..999999 skip existing files. Paths remain /LOGS/01_OBD_<number>.TXT or /LOGS/01_CAN_<number>.ASC; the ID rename does not rename old files or reset numbering.',
 'Headers include actual firmware, SkiDrive ID, path, config fingerprint and mode settings. CAN uses ASC comments/trigger blocks; no synchronized calendar date is added.',
 'Cap: 250000000 decimal bytes including header; CAN reserves the end marker. Rotate before a write would exceed the cap. Capture queues and CAN time origin survive rotation.',
 'Footer, flush, open or header failure marks recording failed. Estimated SD usage counts successful writes; old files are never silently deleted.'
])
notes(24,[
 'stopRun is idempotent. Finish schedule accounting, cancel queued Mode04 and the diagnostic transaction, disable run/TX readiness, and snapshot capture cutoff/FIFO pending atomically.',
 'Disable FIFO IRQ and request CAN freeze with FRZ + HALT. CanStopGuard is polled in the loop, with a 250 ms no-ack timeout; no RX reset or software queue purge is used.',
 'Drain both receive queues, log final health counters and CAPTURE_DRAINED, then empty the text queue. The marker precedes final media write/flush and is not by itself successful persistence.',
 'Close only after the guard settles. Ready requires config/SD good, guard safe, no logging fault, zero SD failures, log/capture drops, overruns and unwritten bytes, then successful footer/flush checks.',
 'Final flush error increments sdFailures and latches loggingFault. Close, classify completedClean, mark finished and expose mounted SD even on failure. Failed recording remains failed for normal updates.'
])
nodes(24,{'s':'Startup failed: closing=true; initialize stop guard with controller state',
 'e':'Disable capture/IRQ; snapshot FIFO; request FRZ + HALT and start stop guard',
 'h':'Summary done, text queue empty and CAN stop guard settled?',
 'i':'Write remaining batch/footer; check integrity and freeze; flush/check; close file'})
notes(25,[
 'Read at most 32 input bytes per loop; command capacity is 31 characters. CR/LF terminates; discard an overlong command until terminator. Blank/unknown commands do nothing.',
 'stop/close set stopRequested. prepare_update also latches firmwareUpdateRequested, calls stopRun when active, and reports the current state; repeated preparation cannot clear real faults.',
 'device_info and update_status return the same 18-field snapshot through UsbUpdateProtocol. Hardware is SKIDRIVE_T41_PROTO_A, not unassigned; the public ID is SkiDrive_<number>.',
 'States: not_prepared, preparing, then ready or failed from completedClean. USB-only OBD can reach ready without an ECU or a temporary CAN config after confirmed stop and clean closure.',
 'The external app verifies packages. Core 134-baud HalfKay entry is outside pollStop; flash_enabled remains false because this handler is not a flash writer. No rollback is added.'
])
nodes(25,{'g':'Latch firmwareUpdateRequested; set stop; stopRun if active; reply',
 'f':'Build bounded escaped 18-field JSON with assigned hardware and SkiDrive ID'})
notes(26,[
 'Mode04 timers still update if OLED is unavailable. I2C failure disables the display only; logging continues.',
 'CAN recent activity is within 3000 ms; OBD recent payload within 5000 ms. OBD loss includes two missed probes or an ECU-disconnected stop reason.',
 'Centre badge is ERROR for fault, otherwise LIVE only when recent activity and not closing/finished; otherwise WAIT.',
 'Main status order: default/running, OBD feedback/link, CAN state, SAVING, finished access/loss, UPDATE READY when explicitly requested and clean, fault, then CONFIG ERROR last.',
 'No SD fault displays NO SD CARD; other fault LOG ERROR. Explicit clean preparation shows UPDATE READY even after a completed communication stop; faults/config rejection still override it.'
])
notes(27,[
 'Nonblocking 1500 ms splash: SkiDrive then numeric ID; fault overrides it. New public IDs use validated numeric extraction, preserving the short ID line.',
 'Mode badge x0/w25; right badge x85/w43. Activity is centred between them: ERROR gaps 13 pixels, LIVE/WAIT gaps 16 pixels. Font/layout remain unchanged.',
 'Right badge now alternates V1.2.1 for 2 s, then estimated SD usage for 2 s. Full 1.2.1-dev15 remains in USB/logs. Missing SD and unknown capacity retain SD:NO and SD:-- in the SD phase.',
 'Cycle starts on the first normal status frame. Advance by elapsed two-second periods and toggle on odd parity; unsigned deltas handle clock wrap. No delay() or card scan is inserted.',
 'Main text y12: scale2 for up to10 chars, otherwise1. Bottom pulse moves only while flowing. Transfer unchanged 512-byte framebuffer in 16-byte chunks; I2C failure isolates OLED until restart.'
])
nodes(27,{'e':'Advance 2-second badge phase; draw mode, activity and firmware OR SD label'})
notes(32,[
 'Recording faults remain hardware overflow, receive/text loss, SD short/flush/footer/open failures, unrepresentable CAN ASC frames and bus-off. Startup config/timer/PSRAM failures still block capture.',
 'Diagnostic submission failure still stops as fault. Pending TX at transaction end instead records TX_UNCONFIRMED and initiates a safe stop; it is not a successful ECU response or an automatic SD fault.',
 'CAN freeze timeout adds CAN_STOP_FAILED and latches failure. Guard failure cannot be cleared by repeated prepare commands. Final write error also increments the SD failure count.',
 'OLED failure disables OLED only; console drops do not stop SD logging. Normal, negative, invalid or unverified ECU responses retain their existing trace/result handling.',
 'Summary preserves capture, staging, SD, ISR/timer and job counters. Zero software drops do not prove wire-loss absence. No watchdog, backup-power save, automatic rollback or certification is implied.'
])
PAGES[32]['notes']=[n.replace('in dev9','in this build') for n in PAGES[32]['notes']]
for e in PAGES[8]['edges']:
    if e['source']=='c' and e['target']=='b':e['label']='Next staged frame'

chart('SkiDrive identity, profile and version strings',
 ['ProductIdentity.h: skidriveFormatDeviceId, skidriveNumericId','usb_identity.c: startup_middle_hook'],[
 'The startup hook executes after RAM initialization and before USB enumeration. Read HW_OCOTP_MAC0 low 24 bits; it is a numeric serial source, not a cryptographic identity proof.',
 'The API buffer is now 24 bytes, avoiding truncation with the longer prefix and maximum 24-bit serial. USB descriptor is populated from the friendly name.',
 'Storage paths accept legacy and new prefixes for numeric extraction only. They reject missing digits and non-digit characters; live public identity always uses SkiDrive_.',
 'Base 1.2.1 produces compact V1.2.1; full build adds -dev15. SKIDRIVE_T41_PROTO_A is an owner-assigned compatibility profile for this known normal prototype, not auto-detected security.'
 ],[('a','start','Startup hook after RAM initialization'),('b','process','Read fuse serial: MAC0 & 0xFFFFFF'),('c','process','Format SkiDrive_<serial> in 24-byte API buffer'),('d','process','Build SkiDrive USB string descriptor before enumeration'),('e','process','Runtime publishes product, profile and full version constants'),('f','decision','Caller needs the numeric serial?'),('g','process','Recognize SkiDrive_ or legacy OBD_; require decimal digits'),('h','decision','Valid numeric suffix?'),('i','process','Use existing numeric filename / short splash ID'),('j','fault','Reject log-path identity or display unknown marker'),('k','end','Stable numeric serial; new public prefix and version labels')],
 [('a','b',''),('b','c',''),('c','d',''),('d','e',''),('e','f',''),('f','g','Yes'),('f','k','No'),('g','h',''),('h','i','Yes'),('h','j','No'),('i','k',''),('j','k','')])

chart('CAN stop guard and recording-integrity gates',
 ['UpdatePreparation.h: CanStopGuard, updateClosureSafe','TeensyOBDSDLogger.ino: stopRun, loop final closure'],[
 'begin() acts only in Idle. If CAN never started it is immediately safe; otherwise wait for the controller freeze acknowledgement. Repeated begin cannot reset a stopped or failed guard.',
 'Loop polling checks acknowledgement first, then unsigned elapsed >=250 ms. No acknowledgement -> terminal failure; an acknowledgement already observed is safe. No busy-wait is added.',
 'Queue draining proceeds independently while waiting. Closing can finish only when the guard is settled; failed is settled but not safe, so it cannot produce ready.',
 'The closure gate requires valid config, good SD, no logging fault, CAN stopped, and zero SD failures, log drops, capture drops, hardware overruns and unwritten bytes. Footer/final flush checks may still fail afterward.'
 ],[('a','start','stopRun or startup-failure closure'),('b','decision','Guard still Idle?'),('c','process','Keep existing guard state'),('d','decision','CAN controller was started?'),('e','process','Set Stopped immediately'),('f','process','Request FRZ + HALT; set Waiting and start time'),('g','decision','Loop observes freeze acknowledgement?'),('h','process','Set Stopped; record CAN_STOPPED'),('i','decision','No acknowledgement for at least 250 ms?'),('j','fault','Set Failed; latch loggingFault; record CAN_STOP_FAILED'),('k','process','Continue USB, capture drain and SD services'),('l','decision','Guard settled and queues drained?'),('m','process','Apply integrity gate; final footer/flush checks; close'),('n','end','Clean -> ready; any gate failure -> failed')],
 [('a','b',''),('b','c','No'),('b','d','Yes'),('d','e','No'),('d','f','Yes'),('f','g','Next loop'),('g','h','Yes'),('g','i','No'),('i','j','Yes'),('i','k','No'),('k','g','Next poll'),('c','l',''),('e','l',''),('h','l',''),('j','l',''),('l','k','No'),('l','m','Yes'),('m','n','')])

chart('USB snapshot formatting and escaped diagnostics',
 ['UsbUpdateProtocol.h: escapeUpdateReason, formatUsbUpdateReply','TeensyOBDSDLogger.ino: updateStatus'],[
 'Both identity/status commands have the same 18 fields. Protocol/product/type, ID/full firmware/profile, mode/state, SD/OLED flags, logging fault, three recording counters, ESR, stop reason and flash_enabled are included.',
 'The stop reason uses a bounded 256-byte temporary. Quotes and backslashes are escaped; control bytes below 0x20 become JSON Unicode escape sequences. Insufficient capacity fails formatting.',
 'The complete reply uses a bounded 768-byte caller buffer, prefix @UPDATE plus one space, one JSON object and LF. No partial JSON is queued if formatting fails.',
 'sd_mounted and oled_ready describe initialized/communicating resources, not a fresh physical/media or visual test. ESR is raw status; flash_enabled=false means no in-app flash writer.'
 ],[('a','start','device_info, update_status or prepare_update response'),('b','process','Select state from closing/finished/completedClean'),('c','process','Build UsbUpdateSnapshot with assigned profile and counters'),('d','decision','Required pointers and output capacity valid?'),('e','process','Escape stop reason into bounded temporary buffer'),('f','decision','Reason fits without truncation?'),('g','process','Format all 18 fields with @UPDATE prefix and LF'),('h','decision','Complete result fits caller buffer?'),('i','process','Queue complete reply to USB console'),('j','fault','Return false; queue UPDATE_REPLY_FORMAT_ERROR'),('k','end','Continue normal loop; no flash programming here')],
 [('a','b',''),('b','c',''),('c','d',''),('d','e','Yes'),('d','j','No'),('e','f',''),('f','g','Yes'),('f','j','No'),('g','h',''),('h','i','Yes'),('h','j','No'),('i','k',''),('j','k','')])

chart('Two-second firmware and SD badge alternation',
 ['TeensyOBDSDLogger.ino: updateDisplay','ProductIdentity.h: firmware base/full/badge constants'],[
 'Only the top-right badge alternates. OBD/CAN mode remains left; LIVE/WAIT/ERROR remains centre. UPDATE READY is a main message, not a replacement for the error-priority rules.',
 'The 1500 ms splash precedes the first normal frame unless a fault overrides it. Initialize the cycle only when entering the normal layout; show compact firmware first.',
 'Elapsed periods = unsigned(now-cycleAt)/2000. Advance cycleAt by all whole periods, toggling only when the count is odd. Delayed refreshes preserve phase without replaying frames.',
 'Firmware phase displays V1.2.1; SD phase displays estimated used percentage, SD:NO or SD:--. New log headers and USB retain exact 1.2.1-dev15. Frame transfer stays chunked/nonblocking.'
 ],[('a','start','A new normal OLED frame is due'),('b','decision','Cycle already initialized?'),('c','process','Set cycleAt=now; firmware phase first'),('d','process','Compute whole elapsed 2000 ms periods'),('e','decision','At least one whole period elapsed?'),('f','process','Advance epoch; toggle phase for odd period count'),('g','decision','Firmware phase selected?'),('h','process','Right badge = V1.2.1'),('i','process','Right badge = estimated SD label'),('j','process','Draw mode + activity + selected right badge'),('k','process','Draw main status and moving/held bottom line'),('l','end','Transmit unchanged framebuffer in 16-byte chunks')],
 [('a','b',''),('b','c','No'),('b','d','Yes'),('c','d',''),('d','e',''),('e','f','Yes'),('e','g','No'),('f','g',''),('g','h','Yes'),('g','i','No'),('h','j',''),('i','j',''),('j','k',''),('k','l','')])

chart('External app: accept or reject a signed .skfw',
 ['tools/firmware-package/package_tool.py: inspect_package, validate_hex','docs/firmware-package: manifest schema, rules PDF'],[
 'This page describes the reference validator and required Windows behaviour, not a flash/signature verifier inside the logger. The actual app implementation has not been inspected here.',
 'A .skfw is a ZIP with exactly manifest.json, firmware.hex, release-notes.txt and signature.ed25519 at root. Reject duplicates, extra paths, links, encryption and unsupported containers; enforce metadata and 16 MiB package/expanded limits.',
 'Use an independently app-trusted Ed25519 public key. Verify the exact manifest bytes, then bind the HEX size/hash and validate its records/addresses. Never trust a key delivered by the package itself.',
 'The bench key is not a production trust anchor. Templates are preview-only, unknown/wrong signatures fail, and package acceptance never proves selected-device readiness. Release notes do not authorize actions.'
 ],[('a','start','User selects one .skfw file'),('b','decision','Container, limits and manifest structure valid?'),('c','decision','Signed release kind, not integration template?'),('d','decision','Key ID independently trusted for this app?'),('e','decision','Ed25519 verifies exact manifest bytes?'),('f','decision','HEX size/hash, checksums and address rules pass?'),('g','decision','Signed target matches known normal hardware and version policy?'),('h','process','Package accepted; still require live device preparation'),('x','fault','Reject installation; report the specific failed check'),('z','end','No firmware command until package and device gates pass')],
 [('a','b',''),('b','c','Yes'),('b','x','No'),('c','d','Yes'),('c','x','No'),('d','e','Yes'),('d','x','No'),('e','f','Yes'),('e','x','No'),('f','g','Yes'),('f','x','No'),('g','h','Yes'),('g','x','No'),('h','z',''),('x','z','')])

chart('External app and firmware: normal USB-only update',
 ['TeensyOBDSDLogger.ino: pollStop, stopRun, updateStatus','docs/firmware-package/firmware-update-usb.md: app contract'],[
 'No vehicle/ECU or temporary CAN-mode config is required with dev13+. Keep stable USB power, CAN disconnected and MTP transfers finished. Use valid existing config; genuine recording faults still block.',
 'Require exactly one Teensy/bootloader target before programming. Save selected API ID and known hardware profile; USB name/COM number alone is insufficient. Normal vs locked comes from provisioning, not a new USB field.',
 'prepare_update closes capture, drains and verifies CAN/SD safety. Poll with bounded retries. States preparing/not_prepared are not install permission; failed/missing readiness aborts the normal route.',
 'After ready, core 134-baud line coding enters HalfKay; the external hidden CLI programs the verified HEX. After reboot require same ID/profile and exact signed target version. Loader exit zero alone is not success.'
 ],[('a','start','App authenticates package; selects known normal logger'),('b','process','Confirm USB-only, stable power, finished SD transfers'),('c','process','Read identity; save selected ID and target version'),('d','process','Send prepare_update; firmware stops and saves'),('e','decision','Fresh update_status reports clean ready?'),('f','process','If preparing: bounded query retries until deadline'),('g','fault','Failed or timeout: abort normal installation'),('h','process','After ready: 134-baud trigger; close COM'),('i','process','Wait for HalfKay; hidden CLI with verified HEX and timeout'),('j','decision','Application returns with same ID/profile and exact version?'),('k','end','Verified update success'),('l','fault','Unverified result: report failure; controlled service recovery')],
 [('a','b',''),('b','c',''),('c','d',''),('d','e',''),('e','h','Yes'),('e','f','Still preparing'),('e','g','Failed'),('f','e','Reply before deadline'),('f','g','Deadline'),('h','i',''),('i','j',''),('j','k','Yes'),('j','l','No')])

chart('Controlled service recovery and trust boundary',
 ['docs/firmware-package/firmware-update-usb.md: recovery boundary','docs/firmware-package/bench: known-unit service records'],[
 'This is an operator-controlled service procedure, not an automatic fault bypass in the normal updater. Dev11/dev12 already failed without an ECU need an initial service upgrade to obtain the USB-only fix.',
 'Check the known unit, available closed log/counters and approved image before service programming. If the app responds, record actual ID/version; if it does not, use the physical unit/provisioning record.',
 'Brief press/release of the Teensy Program/Recovery button enters HalfKay. It is not GPIO40 Mode04. Do not describe a factory-restore hold as a normal update step.',
 'HalfKay appearance cannot prove the app API ID. Keep one intended target connected, authenticate a compatible image, then verify same ID/profile/version after restart. No automatic rollback or old-image survival is promised.'
 ],[('a','start','Normal update failed or old application cannot prepare'),('b','process','Stop normal installer; keep CAN disconnected and USB stable'),('c','decision','Application identity/status responds?'),('d','process','Record actual ID/version and available closure/fault evidence'),('e','process','Identify known physical unit using service record'),('f','decision','Operator authorizes compatible authenticated service image?'),('g','process','Use explicit core service entry or brief physical Program button'),('h','process','Confirm intended single HalfKay target; program verified HEX'),('i','decision','Restart identity/profile/version verified?'),('j','end','Record successful service recovery'),('x','fault','Stop; report incomplete recovery and escalate')],
 [('a','b',''),('b','c',''),('c','d','Yes'),('c','e','No'),('d','f',''),('e','f',''),('f','g','Yes'),('f','x','No'),('g','h',''),('h','i',''),('i','j','Yes'),('i','x','No')])

chart('Bench release lifecycle and version-only tests',
 ['ProductIdentity.h: base, full and badge versions','docs/firmware-package/bench: dev12, dev13, dev14, dev15 records'],[
 'Build/sign/package operations run on the development PC, not on Teensy. Local bench scripts produced these candidates; this atlas does not claim a finished production signing service or app implementation.',
 'Dev13 introduced USB-only clean readiness. Dev14 changed only dev13 to dev14 in the image. Dev15 changes full 1.2.0-dev14 to 1.2.1-dev15 and compact V1.2.0 to V1.2.1; no other programmed bytes changed.',
 'Reuse the independently provisioned bench public key for compatible devices; the private test key stays outside Git, app and package. Production needs separately protected signing credentials and approval.',
 'Source snapshot is dev15. Dev13 readiness was tool-verified; the user reported dev14 working. Dev15 package/app/OLED confirmation remains pending. Never turn a generated package into a claim that it was installed.'
 ],[('a','start','Owner requests a bench candidate / version test'),('b','process','Review changes; set base/full version and badge label'),('c','process','Compile approved normal-Teensy Serial+MTP source'),('d','decision','Image/source comparison matches intended changes?'),('e','process','Record target, version, exact HEX size/hash and source commit'),('f','process','Sign exact manifest with retained private bench key'),('g','process','Create four-file .skfw; verify signature/schema/HEX and negative cases'),('h','process','Share .skfw; public key already trusted separately by test app'),('i','process','User/app performs live install, identity/version and OLED checks'),('j','decision','Actual test result confirmed?'),('k','end','Record verified result and any limits'),('x','fault','Stop release or keep live test explicitly pending')],
 [('a','b',''),('b','c',''),('c','d',''),('d','e','Yes'),('d','x','No'),('e','f',''),('f','g',''),('g','h',''),('h','i',''),('i','j',''),('j','k','Yes'),('j','x','No / not yet')])


# Match the reference inspector's actual gate order (HEX checks precede signature).
PAGES[37]['edges']=[dict(source=a,target=b,label=c) for a,b,c in
 [('a','b',''),('b','f','Yes'),('b','x','No'),('f','c','Yes'),('f','x','No'),
  ('c','d','Yes'),('c','x','No'),('d','e','Yes'),('d','x','No'),
  ('e','g','Yes'),('e','x','No'),('g','h','Yes'),('g','x','No'),('h','z',''),('x','z','')]]
nodes(35,{'k':'Continue drain/services; poll guard only while Waiting'})
for edge in PAGES[34]['edges']:
    if edge['source']=='k' and edge['target']=='g':edge['label']='Guard Waiting'
PAGES[34]['edges'].append(dict(source='k',target='l',label='Guard settled'))


def export():
    identity=(SRC/'ProductIdentity.h').read_text()
    base=re.search(r'SKIDRIVE_FIRMWARE_BASE_VERSION "([^"]+)"',identity)[1]
    suffix=re.search(r'SKIDRIVE_FIRMWARE_VERSION SKIDRIVE_FIRMWARE_BASE_VERSION "([^"]+)"',identity)[1]
    version=base+suffix
    assert version=='1.2.1-dev15','Review required before regenerating another version'
    git=['git','-c',f'safe.directory={ROOT.parent.as_posix()}']
    commit=subprocess.check_output(git+['rev-parse','0b61feb'],text=True).strip()
    relative=SRC.relative_to(ROOT.parent).as_posix()
    check=subprocess.run(git+['diff','--quiet',commit,'--',relative])
    assert check.returncode==0,'Review required: runtime differs from pinned source snapshot'
    module_charts={pathlib.Path(f['file']).name:f['charts'] for f in BASE['source_files']}
    module_charts.update({'TeensyOBDSDLogger.ino':'01,03,06-11,13-15,20-27,32,35-37,39',
      'ProductIdentity.h':'02,23,25,27,34,37,41','StoragePaths.h':'03,23,34',
      'usb_identity.c':'02,25,29,34','UpdatePreparation.h':'07,24-25,32,35,39',
      'UsbUpdateProtocol.h':'25,36,39'})
    files=[]
    inventory=['# Source-to-flowchart coverage','',f'Firmware snapshot: {version}; code reference: {commit}.','',
      '41 pages: 1-37 firmware runtime, 38-41 external validation/app/service/release processes.',
      'The dev9 baseline remains unchanged. Unchanged runtime modules are verified against its stored hashes before inheriting their reviewed charts.',
      'This is behavioural/module coverage, not instruction-level completeness, certification, hardware attestation or independent external-driver verification.','']
    function_re=re.compile(r'(?m)^[ \t]*(?:[A-Za-z_][\w:<>,& \t]*[ \t]+)?[*& \t]*([A-Za-z_~][\w:]*)\s*\([^;{}#]*\)\s*(?:const\s*)?(?:override\s*)?(?::[^{}\n]*)?\{')
    for f in sorted(SRC.rglob('*')):
        if not f.is_file():continue
        assert f.name in module_charts, f'Unmapped module: {f.name}'
        text=f.read_text(errors='replace');functions=[]
        for m in function_re.finditer(text):
            if m[1] not in {'if','for','while','switch','catch','defined','ATOMIC_BLOCK'}:
                functions.append(dict(name=m[1],line=text.count('\n',0,m.start())+1))
        if f.name=='TeensyOBDSDLogger.ino':
            for method in ['read','flush']:
                m=re.search(r'\b'+method+r'\(\) override',text)
                functions.append(dict(name=method,line=text.count('\n',0,m.start())+1))
            functions.sort(key=lambda x:x['line'])
        entry=dict(file=f.relative_to(ROOT).as_posix(),sha256=hashlib.sha256(f.read_bytes()).hexdigest(),
                   lines=len(text.splitlines()),charts=module_charts[f.name],function_index=functions)
        files.append(entry)
        inventory += [f"## {entry['file']}",f"Charts: {entry['charts']}. Lines: {entry['lines']}. SHA-256: `{entry['sha256']}`.",'']
        inventory += [f"- `{v['name']}` - line {v['line']}" for v in functions]+['']
    for p in PAGES:
        ids={n['id'] for n in p['nodes']}
        assert len(ids)==len(p['nodes']),p['title']
        assert all(e['source'] in ids and e['target'] in ids for e in p['edges']),p['title']
    spec=dict(title='SkiDrive OBD/CAN firmware and update flowcharts',version=version,
              source_commit=commit[:7],source_commit_full=commit,baseline_commit='125bcc7',
              runtime_pages=list(range(1,38)),external_process_pages=list(range(38,42)),
              pages=PAGES,source_files=files)
    OUT.mkdir(parents=True,exist_ok=True)
    (OUT/'flowcharts.source.json').write_text(json.dumps(spec,indent=2)+'\n',encoding='utf-8')
    (OUT/'source-coverage.md').write_text('\n'.join(inventory),encoding='utf-8')
    print(f'{len(PAGES)} charts; {len(files)} source files; snapshot {commit[:7]}')


if __name__=='__main__':export()

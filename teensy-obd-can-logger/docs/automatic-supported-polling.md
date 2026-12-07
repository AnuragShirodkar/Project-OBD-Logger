# Automatic supported-identifier polling — dev24

## When it is selected

A valid OBD configuration with `"requests": []`, or with requests omitted, selects automatic polling. The existing CAN/OBD/SD startup menu and two-second confirmation remain. Missing/invalid configuration files, malformed JSON, invalid addressing/timing, null/string/object requests, or malformed nonempty entries remain CONFIG ERROR and do not silently start automatic polling. CAN configurations still omit requests and reject an OBD requests field.

A nonempty explicit list retains its existing behaviour: up to 256 unique JSON request entries, filtered conservatively against discovered support; unknown support remains enabled. Automatic polling does not add identifiers to a nonempty explicit list or overwrite the user's SD file.

Example: copy `config.obd.auto.example.json` as `/CONFIG/config_obd.json`, preserving suitable addressing/bitrate/startup settings. It uses a 100-second delay after each saved automatic round. Set round_delay_sec to 0 for continuous rounds. Omitting requests has the same automatic meaning as an empty array; `requests: null` does not.

## Which identifiers are generated

The existing scan collects positive supported-identifier maps for Modes 01, 02 (freeze frame **00**), 06 and 09, following advertised ranges through E0 with bounded retries. After the scan completes, the logger builds the union of identifiers positively advertised by the observed ECUs. A duplicate advertised by several ECUs becomes one mode/identifier request, while responses from those ECUs are still collected separately.

Order is Mode 01, then 02, 06 and 09; identifiers increase within each mode. Support-range query identifiers 00/20/40/60/80/A0/C0/E0 are already logged during discovery and are not added as repeated measurement jobs. Mode 02 jobs contain the frame byte 00. No measurements are guessed from silent, missing, negative, incomplete or invalid support maps.

Modes 03/07/0A have no PID bitmap and are not automatically added. Users can still request them using a nonempty explicit list. Mode 04 remains deliberate button operation; Modes 05/08 are not added. This feature does not add UDS, CAN FD or new PID decoding rules.

Advertised support is not a guarantee that a currently available usable measurement will be returned. Freeze-frame data may be absent; static vehicle information may repeat; some replies may time out, be negative or fail validation. Existing raw-frame/payload logging retains that evidence. A valid but unimplemented data definition is not automatically a decoded engineering value. Discovery is not a full SAE catalogue or certification claim.

## Capacity and memory

Each JSON file still has its independent 32768-byte maximum. Explicit JSON lists still have a 256-entry maximum.

The runtime job array now accommodates **992 automatic entries**: four service identifier spaces, each with 248 non-map identifiers in 01..FF. This is a structural bound on the generated namespace, not a claim that any vehicle supports 992 PIDs. The generator counts required entries before writing the list; insufficient capacity is a hard failure, never a silently truncated list. The bounded job array reserves more internal RAM even for explicit/CAN configurations; the final link report measures the increase. PSRAM capture/text queue capacities are unchanged.

ECU inventory remains eight responders. If it overflows, AUTO_DISCOVERY_INCOMPLETE is logged. Known positive evidence can still be polled, but the result must not be described as a complete inventory of all vehicle ECUs. Missing advertised ranges may also leave the list incomplete. Automatic mode polls confirmed evidence only; the explicit-list policy of retaining uncertain requested jobs is unchanged.

## Runtime and recovery

Sequential requests, all-expected-response completion, fixed 70 ms initial-response deadline and longer ISO-TP/pending limits remain unchanged. Each automatic round visits the generated list once. After the final request result is saved/flushed, round_delay_sec applies as before. Exit warning, direct Mode 04 hold, serial stop/update preparation, fault handling, log rotation and first-event timestamps remain.

If no identifiers are confirmed, OLED shows **NO PIDS** with WAIT activity. The logger keeps USB/button/raw capture services active and retries discovery five seconds after the scan completed. It does not guess a full catalogue, expose SD automatically or label all identifiers unsupported. The polling-duration timer begins only when a usable list starts, as with explicit-list discovery. A round delay does not apply before a usable round exists.

After communication recovery and valid ECU contact, discovery refreshes and automatic jobs are rebuilt from the fresh maps. Old automatic jobs do not remain scheduled. The existing recording file/timebase and capture counters continue. Generated per-job submission counts restart with the rebuilt list, while transaction/capture totals remain run-level. A new recording still resets the epoch normally.

The first file header reports automatic selection with zero entries until discovery resolves it. AUTO_POLL_READY reports the generated count, and PID_FILTER comments list each scheduled mode/identifier. AUTO_POLL_EMPTY documents no evidence and retry; AUTO_POLL_FAILED reports generation failure. Rotated headers report the currently resolved entry count. These are ASC comments, not invented CAN frames. An ECU-by-job debug matrix is omitted in automatic mode to avoid excessive generation-time output; the original discovery replies remain in the raw/payload trace.

## Validation required

Host tests cover missing/empty vs invalid request lists, four-service map union, duplicate ECUs, unknown evidence, frame 00, excluded services/map queries, highest range, the full 992-entry namespace, insufficient capacity without partial writes, two complete scheduler cycles, round delay and stale-list clearing. Tests do not establish actual support in a vehicle.

Bench-test an empty-list configuration on the spare ECU, compare generated identifiers with its actual maps and verify repeated requests/results. Also test a nonempty list, missing/invalid maps, no ECU, changing ECU/recovery, eight-responder overflow, 29-bit addressing, stop/exit/update while discovering, and SD/bus load. No flowcharts were changed. No configuration on a connected logger is automatically edited by this source update.

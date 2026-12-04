"""Independent python-can check of the OBD fixture emitted by test_obd_asc.cpp."""
import sys
import can

with can.ASCReader(sys.argv[1]) as reader:
    frames = list(reader)
assert len(frames) == 2
assert frames[0].arbitration_id == 0x7DF and not frames[0].is_rx
assert frames[1].arbitration_id == 0x7E8 and frames[1].is_rx
assert abs(frames[0].timestamp - .001) < 1e-9
assert abs(frames[1].timestamp - .002) < 1e-9
assert bytes(frames[0].data) == bytes([2, 1, 12, 0, 0, 0, 0, 0])
assert bytes(frames[1].data) == bytes([4, 0x41, 12, 0x1A, 0xF8, 0, 0, 0])
print('Independent OBD ASC import passed: Tx/Rx, payloads, elapsed time and comment exclusion')

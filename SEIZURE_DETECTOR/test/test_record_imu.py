import csv
import io
from pathlib import Path
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from tools import record_imu


class FakePort:
    def __init__(self, lines):
        self.lines = iter(lines)

    def readline(self):
        return next(self.lines)


class RecorderTests(unittest.TestCase):
    def test_records_samples_and_marks_long_gaps(self):
        port = FakePort([
            b"100,0,0,1,0,0,0\n",
            b"140,0.1,0,1,0,0,0\n",
            b"# ERROR: IMU sample read failed\n",
        ])
        output = io.StringIO(newline="")
        with self.assertRaises(record_imu.RecordingError):
            record_imu.record_stream(port, csv.writer(output), "walking", 10)
        rows = list(csv.reader(io.StringIO(output.getvalue())))
        self.assertEqual(rows[0], record_imu.OUTPUT_HEADER)
        self.assertEqual(rows[1][1:], ["100", "0", "0", "1", "0", "0", "0", "walking", ""])
        self.assertEqual(rows[2][-2:], ["walking", "40"])

    def test_timestamp_wrap_and_reset(self):
        self.assertEqual(record_imu.timestamp_gap(0xFFFFFFF8, 12), 20)
        with self.assertRaises(record_imu.RecordingError):
            record_imu.timestamp_gap(1000, 10)
        with self.assertRaises(record_imu.RecordingError):
            record_imu.timestamp_gap(1000, 1000)

    def test_rejects_bad_sample_and_partial_serial_line(self):
        for line in ("1,0,0,0,0,0", "1,nan,0,0,0,0,0", "-1,0,0,0,0,0,0"):
            with self.subTest(line=line), self.assertRaises(record_imu.RecordingError):
                record_imu.parse_sample(line)
        with self.assertRaises(record_imu.RecordingError):
            record_imu.read_line(FakePort([b"10,0,0"]))


if __name__ == "__main__":
    unittest.main()

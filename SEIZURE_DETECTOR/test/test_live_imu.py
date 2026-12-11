import math
from pathlib import Path
import queue
import sys
import threading
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from tools import live_imu


class LiveImuTests(unittest.TestCase):
    def test_spectrum_finds_periodic_accel_and_gyro_signals(self):
        history = live_imu.SignalHistory()
        for i in range(128):
            phase = 2 * math.pi * 4 * i / 50
            history.add(i * 20, (math.sin(phase), 0, 1, 0, 10 * math.sin(phase), 0))
        frequencies, amplitudes, rate = history.spectra()
        self.assertAlmostEqual(rate, 50)
        self.assertAlmostEqual(frequencies[amplitudes[:, 0].argmax()], 4, delta=0.2)
        self.assertAlmostEqual(frequencies[amplitudes[:, 4].argmax()], 4, delta=0.2)

    def test_gap_and_saturation_invalidate_window(self):
        history = live_imu.SignalHistory()
        for i in range(128):
            history.add(i * 20, (0, 0, 1, 0, 0, 0))
        self.assertIsNotNone(history.spectra())
        history.add(2600, (0, 0, 1, 0, 0, 0))
        self.assertEqual(history.gaps, 1)
        self.assertIsNone(history.spectra())
        history.add(2620, (2, 0, 0, 0, 0, 0))
        self.assertEqual(history.saturated, 1)
        self.assertEqual(len(history.window), 0)
        history.add(2640, (0, 0, 1, 0, 287, 0))
        self.assertEqual(history.saturated, 2)

    def test_timestamp_wrap_keeps_elapsed_time(self):
        history = live_imu.SignalHistory()
        history.add(0xFFFFFFF8, (0, 0, 1, 0, 0, 0))
        history.add(12, (0, 0, 1, 0, 0, 0))
        self.assertEqual(history.elapsed_ms, 20)
        self.assertEqual(history.gaps, 0)

    def test_reader_surfaces_device_error_after_sample(self):
        class FakePort:
            def __init__(self):
                self.lines = iter([
                    b"100,0,0,1,0,0,0\n",
                    b"# ERROR: IMU sample read failed\n",
                ])

            def readline(self):
                return next(self.lines)

        samples = queue.Queue()
        errors = queue.SimpleQueue()
        live_imu.read_stream(FakePort(), samples, errors, threading.Event())
        self.assertEqual(samples.get_nowait(), (100, (0, 0, 1, 0, 0, 0)))
        self.assertIn("Device reported an error", errors.get_nowait())


if __name__ == "__main__":
    unittest.main()

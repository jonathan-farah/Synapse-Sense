import argparse
from collections import deque
import queue
import sys
import threading
import time

import matplotlib.pyplot as plt
from matplotlib.animation import FuncAnimation
import numpy as np
import serial

from tools.record_imu import (
    DEVICE_HEADER,
    GAP_WARNING_MS,
    SAMPLE_TIMEOUT_SECONDS,
    RecordingError,
    parse_sample,
    read_line,
    timestamp_gap,
    wait_for_header,
)


FFT_SAMPLES = 128
HISTORY_SAMPLES = 500
ACCEL_LIMIT_G = 32760 * 0.000061
GYRO_LIMIT_DPS = 32760 * 0.00875


class SignalHistory:
    def __init__(self):
        self.samples = deque(maxlen=HISTORY_SAMPLES)
        self.window = deque(maxlen=FFT_SAMPLES)
        self.previous_timestamp = None
        self.elapsed_ms = 0
        self.gaps = 0
        self.saturated = 0

    def add(self, timestamp, values):
        gap = timestamp_gap(self.previous_timestamp, timestamp)
        if gap is not None:
            self.elapsed_ms += gap
            if gap > GAP_WARNING_MS:
                self.gaps += 1
                self.samples.clear()
                self.window.clear()
        self.previous_timestamp = timestamp
        sample = (self.elapsed_ms / 1000, *values)
        self.samples.append(sample)
        if any(abs(value) >= ACCEL_LIMIT_G for value in values[:3]) or any(
            abs(value) >= GYRO_LIMIT_DPS for value in values[3:]
        ):
            self.saturated += 1
            self.window.clear()
        else:
            self.window.append(sample)

    def spectra(self):
        if len(self.window) != FFT_SAMPLES:
            return None
        data = np.asarray(self.window)
        duration = data[-1, 0] - data[0, 0]
        if not 2 <= duration <= 3:
            return None
        sample_rate = (FFT_SAMPLES - 1) / duration
        weights = np.hanning(FFT_SAMPLES)
        centered = data[:, 1:] - data[:, 1:].mean(axis=0)
        amplitudes = np.abs(np.fft.rfft(centered * weights[:, None], axis=0))
        amplitudes *= 2 / weights.sum()
        amplitudes[-1] /= 2
        return np.fft.rfftfreq(FFT_SAMPLES, 1 / sample_rate), amplitudes, sample_rate


def read_stream(port, samples, errors, stop):
    last_sample = time.monotonic()
    try:
        while not stop.is_set():
            line = read_line(port)
            if line and line.startswith("#"):
                print(line, file=sys.stderr)
                if line.startswith("# ERROR"):
                    raise RecordingError("Device reported an error")
            elif line and line != DEVICE_HEADER:
                timestamp, fields = parse_sample(line)
                values = tuple(float(value) for value in fields[1:])
                try:
                    samples.put_nowait((timestamp, values))
                except queue.Full as exc:
                    raise RecordingError("Plotter could not keep up; samples lost") from exc
                last_sample = time.monotonic()
            if time.monotonic() - last_sample >= SAMPLE_TIMEOUT_SECONDS:
                raise RecordingError("No samples received for 3 seconds")
    except (OSError, UnicodeError, serial.SerialException, RecordingError) as exc:
        errors.put(str(exc))


def plot_live(port):
    samples = queue.Queue(maxsize=1024)
    errors = queue.SimpleQueue()
    stop = threading.Event()
    worker = threading.Thread(target=read_stream, args=(port, samples, errors, stop))
    worker.start()
    state = SignalHistory()
    fig, axes = plt.subplots(2, 2, figsize=(12, 8))
    fig.canvas.manager.set_window_title("SynapSense live motion - not a seizure detector")
    colors = ("tab:red", "tab:green", "tab:blue")
    labels = ("X", "Y", "Z")
    plots = []
    for axis, title, ylabel in (
        (axes[0, 0], "Acceleration", "g"),
        (axes[1, 0], "Angular velocity", "degrees/s"),
        (axes[0, 1], "Acceleration spectrum", "amplitude (g)"),
        (axes[1, 1], "Gyroscope spectrum", "amplitude (degrees/s)"),
    ):
        lines = [axis.plot([], [], color=color, label=label)[0]
                 for color, label in zip(colors, labels)]
        axis.set_title(title)
        axis.set_ylabel(ylabel)
        axis.set_xlabel("seconds" if len(plots) < 2 else "Hz")
        axis.grid(True)
        axis.legend(loc="upper right")
        plots.append(lines)
    fig.tight_layout(rect=(0, 0, 1, 0.94))
    failure = None

    def update(_):
        nonlocal failure
        while True:
            try:
                timestamp, values = samples.get_nowait()
            except queue.Empty:
                break
            try:
                state.add(timestamp, values)
            except RecordingError as exc:
                failure = str(exc)
                stop.set()
                break
        try:
            failure = errors.get_nowait()
        except queue.Empty:
            pass

        if state.samples:
            data = np.asarray(state.samples)
            x = data[:, 0] - data[-1, 0]
            for i in range(3):
                plots[0][i].set_data(x, data[:, i + 1])
                plots[1][i].set_data(x, data[:, i + 4])
            for axis in (axes[0, 0], axes[1, 0]):
                axis.relim()
                axis.autoscale_view()

        spectrum = state.spectra()
        if spectrum is None:
            for lines in plots[2:]:
                for line in lines:
                    line.set_data([], [])
            rate_text = "waiting for a valid 128-sample window"
        else:
            frequencies, amplitudes, rate = spectrum
            for i in range(3):
                plots[2][i].set_data(frequencies[1:], amplitudes[1:, i])
                plots[3][i].set_data(frequencies[1:], amplitudes[1:, i + 3])
            rate_text = f"estimated rate {rate:.1f} Hz"
        for axis in (axes[0, 1], axes[1, 1]):
            axis.relim()
            axis.autoscale_view()

        if failure:
            fig.suptitle(f"STOPPED: {failure}", color="red")
            stop.set()
        else:
            fig.suptitle(f"Experimental only | {rate_text} | gaps: {state.gaps} | "
                         f"near saturation: {state.saturated}")

    animation = FuncAnimation(fig, update, interval=100, cache_frame_data=False)
    try:
        plt.show()
    finally:
        stop.set()
        worker.join(timeout=2)
        if worker.is_alive():
            print("Warning: serial reader did not stop", file=sys.stderr)
        del animation
    if failure:
        raise RecordingError(failure)


def main():
    parser = argparse.ArgumentParser(description="Live IMU plots; not a seizure detector.")
    parser.add_argument("--port", required=True, help="Device serial port, e.g. COM5")
    args = parser.parse_args()
    try:
        with serial.Serial(args.port, 115200, timeout=0.5) as port:
            wait_for_header(port)
            plot_live(port)
    except (OSError, UnicodeError, serial.SerialException, RecordingError) as exc:
        print(f"Live plot failed: {exc}", file=sys.stderr)
        return 1
    except KeyboardInterrupt:
        return 130
    return 0


if __name__ == "__main__":
    sys.exit(main())

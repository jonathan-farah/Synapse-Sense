import argparse
import csv
from datetime import datetime, timezone
import math
import sys
import time

import serial


DEVICE_HEADER = "timestamp_ms,ax_g,ay_g,az_g,gx_dps,gy_dps,gz_dps"
OUTPUT_HEADER = ["host_time_utc", *DEVICE_HEADER.split(","), "label", "gap_ms"]
SAMPLE_TIMEOUT_SECONDS = 3
GAP_WARNING_MS = 30


class RecordingError(Exception):
    pass


def parse_sample(line):
    fields = line.split(",")
    if len(fields) != 7:
        raise RecordingError(f"Malformed sample: {line!r}")
    try:
        timestamp = int(fields[0])
        values = [float(value) for value in fields[1:]]
    except ValueError as exc:
        raise RecordingError(f"Invalid sample: {line!r}") from exc
    if not 0 <= timestamp <= 0xFFFFFFFF or not all(map(math.isfinite, values)):
        raise RecordingError(f"Invalid sample: {line!r}")
    return timestamp, fields


def timestamp_gap(previous, current):
    if previous is None:
        return None
    gap = (current - previous) & 0xFFFFFFFF
    if gap == 0 or gap >= 0x80000000:
        raise RecordingError("Device timestamp repeated or moved backwards; recording stopped")
    return gap


def read_line(port):
    data = port.readline()
    if not data:
        return None
    if not data.endswith(b"\n"):
        raise RecordingError("Incomplete serial line; recording stopped")
    return data.decode("ascii").strip()


def wait_for_header(port):
    port.reset_input_buffer()
    port.write(b"?")
    deadline = time.monotonic() + 5
    while time.monotonic() < deadline:
        line = read_line(port)
        if line == DEVICE_HEADER:
            return
        if line and line.startswith("# ERROR"):
            raise RecordingError(line)
    raise RecordingError("Did not receive the expected IMU header")


def record_stream(port, writer, label, duration):
    writer.writerow(OUTPUT_HEADER)
    start = time.monotonic()
    last_sample = start
    previous_timestamp = None
    samples = 0
    gaps = 0
    try:
        while time.monotonic() - start < duration:
            line = read_line(port)
            now = time.monotonic()
            if line and line.startswith("#"):
                print(line, file=sys.stderr)
                if line.startswith("# ERROR"):
                    raise RecordingError("Device reported an error; recording stopped")
            elif line and line != DEVICE_HEADER:
                timestamp, fields = parse_sample(line)
                gap = timestamp_gap(previous_timestamp, timestamp)
                if gap is not None and gap > GAP_WARNING_MS:
                    gaps += 1
                    print(f"Warning: {gap} ms sample gap at device timestamp {timestamp}",
                          file=sys.stderr)
                writer.writerow([datetime.now(timezone.utc).isoformat(), *fields,
                                 label, "" if gap is None else gap])
                previous_timestamp = timestamp
                last_sample = now
                samples += 1
            if now - last_sample >= SAMPLE_TIMEOUT_SECONDS:
                raise RecordingError("No samples received for 3 seconds; recording stopped")
    except KeyboardInterrupt:
        print("Recording stopped early by user.", file=sys.stderr)
    if samples == 0:
        raise RecordingError("No samples recorded")
    return samples, gaps


def positive_duration(value):
    try:
        duration = float(value)
    except ValueError as exc:
        raise argparse.ArgumentTypeError("duration must be a positive number") from exc
    if not math.isfinite(duration) or duration <= 0:
        raise argparse.ArgumentTypeError("duration must be a positive number")
    return duration


def main():
    parser = argparse.ArgumentParser(description="Record a labeled SynapSense IMU session.")
    parser.add_argument("--port", required=True, help="Device serial port, e.g. COM5")
    parser.add_argument("--output", required=True, help="New CSV file; existing files are not overwritten")
    parser.add_argument("--label", required=True, help="Activity label for this recording")
    parser.add_argument("--duration", required=True, type=positive_duration, help="Recording duration in seconds")
    args = parser.parse_args()
    label = args.label.strip()
    if not label:
        parser.error("--label must not be empty")

    try:
        with serial.Serial(args.port, 115200, timeout=0.5) as port:
            wait_for_header(port)
            with open(args.output, "x", newline="", encoding="utf-8") as output:
                print(f"Recording {label!r} to {args.output}. Press Ctrl+C to stop early.")
                samples, gaps = record_stream(port, csv.writer(output), label, args.duration)
        print(f"Saved {samples} samples; {gaps} gaps exceeded {GAP_WARNING_MS} ms.")
        return 0
    except (OSError, UnicodeError, serial.SerialException, RecordingError) as exc:
        print(f"Recording failed: {exc}. Any output file may be incomplete.", file=sys.stderr)
        return 1
    except KeyboardInterrupt:
        print("Recording cancelled.", file=sys.stderr)
        return 130


if __name__ == "__main__":
    sys.exit(main())

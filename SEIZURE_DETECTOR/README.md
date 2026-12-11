# SynapSense Motion Prototype

SynapSense is an experimental wearable-motion prototype for the **Seeed Studio
XIAO nRF52840 Sense**. It samples the board's LSM6DS3TR-C accelerometer and
gyroscope, calculates FFT-based motion statistics, sends those statistics over
Bluetooth Low Energy (BLE), and blinks the onboard red LED when a configured
rhythmic-motion rule is matched.

## Features

- Accelerometer and gyroscope sampling at a nominal 52 Hz
- Data-ready interrupt driven IMU reads
- 128-sample ArduinoFFT windows with separate real and imaginary buffers
- Dominant-frequency and RMS-motion calculations for both IMU sensors
- Experimental 3–12 Hz rhythmic-motion rule
- Three-second red LED blink on a positive detection
- Serial CSV streaming for recording and debugging
- BLE notifications for phone applications such as nRF Connect
- Python tools for live plotting and labeled data recording

## How to Use

Follow these steps in order for the first complete setup.

### 1. Prepare the hardware

1. Use a Seeed Studio **XIAO nRF52840 Sense**.
2. Connect it to the computer with a USB-C data cable.
3. Run `pio device list` and note the board's serial port, such as `COM5`.

No external accelerometer, gyroscope, or wiring is required.

### 2. Install the required software

1. Install PlatformIO in VS Code or install the PlatformIO CLI.
2. Open this project folder in VS Code.
3. If the Seeed Studio platform is not already installed, run:

   ```powershell
   pio pkg install -g -p https://github.com/Seeed-Studio/platform-seeedboards.git
   ```

4. Install the optional Python recording and plotting dependencies:

   ```powershell
   python -m pip install -r requirements.txt
   ```

### 3. Build and upload the firmware

Build the project:

```powershell
pio run -e xiao_nrf52840_sense
```

Upload the firmware:

```powershell
pio run -e xiao_nrf52840_sense -t upload
```

If uploading fails:

- confirm that the correct board is connected;
- check that the cable supports data;
- close any serial monitor or recorder using the port; and
- run `pio device list` again because the port may change after an upload.

### 4. Verify the IMU over serial

Open the serial monitor:

```powershell
pio device monitor -b 115200
```

The board should print a CSV header followed by readings similar to:

```text
timestamp_ms,ax_g,ay_g,az_g,gx_dps,gy_dps,gz_dps
1234,0.0123,-0.0312,0.9851,1.250,-0.875,0.320
```

Send `?` to display the header and IMU state. Successful initialization is
reported with:

```text
# IMU initialized
```

An FFT result appears after a valid 128-sample window:

```text
# MOTION,start_ms=...,end_ms=...,accel_peak_hz=...,gyro_peak_hz=...,detected=0
```

Do not treat these serial values as medical results.

### 5. Connect with nRF Connect

1. Install **nRF Connect for Mobile** on a phone.
2. Turn on phone Bluetooth and open the scan screen.
3. Scan for `XIAO-SYNAP-SENSOR` and connect.
4. Find service `c37b0001-a613-4c9b-a137-9e2d03d0f181`.
5. Read status characteristic
   `c37b0002-a613-4b9b-a137-9e2d03d0f181`. It should show `IMU_READY`.
6. Select notification characteristic
   `c37b0004-a613-4b9b-a137-9e2d03d0f181`.
7. Enable **Notify**.
8. Wait approximately 2.5 seconds for a statistics packet.

In nRF Connect, the notification will appear as 18 bytes in hexadecimal. The
packet layout is documented in [Motion Statistics Packet](#motion-statistics-packet).
The BLE service is unencrypted and intended only for local bench testing.

### 6. Test the detection and LED

Keep the board attached to the computer and observe the serial monitor:

1. Leave it still for several FFT windows and confirm that `detected=0` is
   normally reported.
2. Move the board rhythmically to create repeated accelerometer and gyroscope
   motion.
3. Watch for `detected=1` in the `# MOTION` line and an `# ALERT` line.
4. The onboard red LED should blink for about three seconds.

Normal rhythmic movement, such as shaking or tapping, may trigger the
experimental rule. A lack of an alert does not prove that an event is absent.

### 7. Plot motion on the computer

Close the serial monitor first so it does not hold the serial port, then run:

```powershell
python -m tools.live_imu --port COM5
```

Replace `COM5` with the port from `pio device list`. Close the plot window to
stop the program.

### 8. Record labeled research data

Close both the serial monitor and live plotter, then record a session:

```powershell
python tools\record_imu.py --port COM5 --duration 60 --label walking --output walking_01.csv
```

Use a new filename for every session and replace `walking` with a truthful
description of the activity. Press `Ctrl+C` to stop before the requested
duration.

### Daily usage sequence

For a typical session:

1. Connect the board.
2. Upload the firmware only if it has changed.
3. Open nRF Connect and subscribe to motion-statistics notifications.
4. Optionally open the serial monitor, recorder, or live plotter.
5. Keep the board's orientation consistent across comparable recordings.
6. Review `# MOTION`, `# ALERT`, BLE packet, and LED behavior.
7. Disconnect when finished.

## Hardware

Required:

- Seeed Studio **XIAO nRF52840 Sense**
- USB-C data cable

The project uses the board's built-in LSM6DS3TR-C IMU, so no external sensor
wiring is required. Do not substitute the standard XIAO nRF52840 board because
it does not include the same onboard sensor.

## Software Requirements

- [PlatformIO](https://platformio.org/)
- Seeed Studio PlatformIO platform
- Python 3.10 or newer for the optional host tools

If the Seeed platform is unavailable, install it with:

```powershell
pio pkg install -g -p https://github.com/Seeed-Studio/platform-seeedboards.git
```

Install the Python dependencies only if using the plotting or recording tools:

```powershell
python -m pip install -r requirements.txt
```

## Build and Upload

Build the main firmware:

```powershell
pio run -e xiao_nrf52840_sense
```

Upload it to the connected board:

```powershell
pio run -e xiao_nrf52840_sense -t upload
```

Open the serial monitor:

```powershell
pio device monitor -b 115200
```

The serial port may change after uploading. List available ports with:

```powershell
pio device list
```

## Serial Output

The raw stream uses this CSV format:

```text
timestamp_ms,ax_g,ay_g,az_g,gx_dps,gy_dps,gz_dps
```

- `timestamp_ms`: device time when the sample was read
- `ax_g`, `ay_g`, `az_g`: acceleration in g
- `gx_dps`, `gy_dps`, `gz_dps`: angular velocity in degrees per second

Send `?` in the serial monitor to request the header and IMU status. Lines
beginning with `#` are status, diagnostics, FFT results, or errors rather than
CSV samples.

The IMU is configured for:

| Setting | Value |
| --- | ---: |
| Accelerometer sample rate | 52 Hz |
| Accelerometer range | ±2 g |
| Gyroscope sample rate | 52 Hz |
| Gyroscope range | ±245 dps |

Readings are uncalibrated and include gravity. Strong movement can saturate
either sensor. Read timestamps are irregular device read times, not guaranteed
sensor acquisition times.

## Motion Analysis

Every window contains 128 accelerometer and gyroscope magnitude samples,
representing approximately 2.46 seconds at the nominal sample rate.

For both sensor streams, the firmware:

1. Stores samples in dedicated real and imaginary FFT vectors.
2. Removes the DC component.
3. Applies a Hann window.
4. Runs ArduinoFFT's forward transform.
5. Calculates the magnitude spectrum.
6. Finds the strongest non-DC frequency.
7. Calculates RMS movement around the window mean.

The experimental rule is positive only when all conditions match in each of
two consecutive, non-overlapping windows (about five seconds total):

| Measurement | Current rule |
| --- | ---: |
| Accelerometer dominant frequency | 3–12 Hz |
| Gyroscope dominant frequency | 3–12 Hz |
| Accelerometer RMS movement | ≥ 0.15 g |
| Gyroscope RMS movement | ≥ 25 dps |
| Peak-frequency difference between sensors | ≤ 0.8 Hz |
| Peak magnitude versus average non-DC spectrum | ≥ 4× for each sensor |

The constants are near the top of
[`src/motion_fft.cpp`](src/motion_fft.cpp). They are engineering starting
points, not published clinical thresholds.

A matching window:

- prints an `# ALERT` line;
- blinks the onboard red LED for three seconds; and
- sets `detected` to `1` in the BLE statistics packet.

The confirmed result means “possible seizure-like movement,” not a confirmed
seizure. Sensor agreement, spectral prominence, and consecutive windows are
intended to reduce false matches from running, shaking, exercise, and other
ordinary rhythmic motion. They do not eliminate those false matches.

Windows are discarded when:

- a sample interval is zero or exceeds 30 ms;
- the window duration falls outside 2–3 seconds; or
- any accelerometer or gyroscope axis approaches raw saturation.

## Bluetooth Low Energy

The firmware advertises as:

```text
XIAO-SYNAP-SENSOR
```

The BLE service is unpaired and unencrypted for bench testing only. Anyone
nearby can connect and observe its values. Do not send personal or health data.

### BLE UUIDs

| Purpose | UUID | Properties |
| --- | --- | --- |
| Service | `c37b0001-a613-4c9b-a137-9e2d03d0f181` | — |
| IMU status | `c37b0002-a613-4b9b-a137-9e2d03d0f181` | Read |
| Test command | `c37b0003-a613-4b9b-a137-9e2d03d0f181` | Write |
| Motion statistics | `c37b0004-a613-4b9b-a137-9e2d03d0f181` | Notify |

The status characteristic returns:

```text
IMU_READY
```

or:

```text
IMU_NOT_READY
```

### Motion Statistics Packet

Each valid 128-sample window produces one 18-byte, little-endian notification:

| Offset | Size | Type | Field |
| ---: | ---: | --- | --- |
| 0 | 1 | `uint8` | Packet version, currently `1` |
| 1 | 1 | `uint8` | Detection result, `0` or `1` |
| 2 | 4 | `float32` | Accelerometer peak frequency in Hz |
| 6 | 4 | `float32` | Accelerometer RMS movement in g |
| 10 | 4 | `float32` | Gyroscope peak frequency in Hz |
| 14 | 4 | `float32` | Gyroscope RMS movement in dps |

### Using nRF Connect

1. Build and upload the main firmware.
2. Open nRF Connect for Mobile on a phone.
3. Scan and connect to `XIAO-SYNAP-SENSOR`.
4. Open the service listed above.
5. Enable **Notify** on the motion-statistics characteristic.
6. View each new packet after the device completes an FFT window.
7. Optionally write the single hex byte `01` to the test-command characteristic
   to request the `TEST ONLY` notification.

Notifications are not guaranteed delivery events. The characteristic name and
packet layout should be added to any companion phone app before decoding.

## Live Plotting

Close the PlatformIO serial monitor before running the live plotter:

```powershell
python -m tools.live_imu --port COM5
```

Replace `COM5` with the board's current serial port. The plot displays:

- acceleration for all three axes;
- angular velocity for all three axes;
- accelerometer frequency spectra;
- gyroscope frequency spectra; and
- sample-gap and saturation indicators.

The plots are calculated on the computer and are not the same as the onboard
accelerometer- and gyroscope-magnitude FFT results.

## Recording Labeled Data

Record an ordinary, truthfully labeled activity:

```powershell
python tools\record_imu.py --port COM5 --duration 60 --label walking --output walking_01.csv
```

The recorder refuses to overwrite an existing output file and adds:

- host receipt time in UTC;
- the raw six-axis IMU values;
- device timestamp;
- activity label; and
- interval since the preceding device sample.

Press `Ctrl+C` to stop early. The recorder stops if samples become invalid or
the serial stream stalls.

Record representative rest and normal activities only. Do not deliberately
induce seizures. Any seizure-event ground truth requires independent clinical
verification, informed consent, and appropriate privacy and ethics procedures.
Recorded motion data may be sensitive health information and should be stored
securely.

## Tests

Run the Python unit tests:

```powershell
python -m unittest discover -s test -v
```

Build the firmware after making changes:

```powershell
pio run -e xiao_nrf52840_sense
```

## Project Structure

```text
src/
  main.cpp           Control loop, interrupt handling, and LED alerts
  imu_sampling.cpp   IMU initialization, register reads, and CSV output
  motion_fft.cpp     Real/imaginary FFT windows and detection rule
  ble_test.cpp       BLE service and motion-statistics notifications
  led_test.cpp       Standalone onboard LED hardware test
tools/
  live_imu.py        Live serial plots and host-side spectra
  record_imu.py      Labeled CSV recorder
test/
  test_live_imu.py   Plotting and signal-window tests
  test_record_imu.py Recorder and input-validation tests
```

## LED Hardware Test

A separate environment is available for checking the onboard RGB LED and
power:

```powershell
pio run -e led_test -t upload
```

The blink loop is currently disabled in
[`src/led_test.cpp`](src/led_test.cpp). Uncomment it before building if you
want the red, green, and blue LEDs to blink in sequence. Upload the main
environment afterward to restore the detector firmware.

## Limitations

- No clinical validation or independently established seizure threshold.
- Normal rhythmic activities can produce false positives.
- Real seizure events can be missed.
- ±2 g and ±245 dps ranges can saturate during strong motion.
- FFT analysis assumes uniformly spaced samples.
- Serial output and BLE are not real-time or guaranteed-delivery channels.
- The BLE service is not authenticated or encrypted.
- Only one BLE central connection is supported.
- FFT computation and serial output can affect sample timing.
- Motion alone cannot reliably establish seizure ground truth.

Calibrate thresholds using representative, consented, independently labeled
data and evaluate false-positive and false-negative rates before drawing any
research conclusions.

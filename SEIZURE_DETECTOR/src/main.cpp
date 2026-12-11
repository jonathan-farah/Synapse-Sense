#include <Arduino.h>
#include "ble_test.h"
#include "imu_sampling.h"
#include "motion_fft.h"

namespace {
constexpr unsigned long kRetryMs = 1000;
constexpr unsigned long kLedBlinkMs = 150;
constexpr unsigned long kLedAlertMs = 3000;

// The ISR only signals work; I2C and serial operations run in loop().
volatile bool interruptPending = false;
bool initialized = false;
bool serialConnected = false;
bool awaitingPair = false;
bool interruptReported = false;
unsigned long lastAttemptMs = 0;
unsigned long lastSampleMs = 0;
unsigned long alertStartMs = 0;
unsigned long lastLedToggleMs = 0;
bool alertActive = false;
bool ledOn = false;

void onImuDataReady() {
  interruptPending = true;
}

void printStreamInfo() {
  Serial.println("timestamp_ms,ax_g,ay_g,az_g,gx_dps,gy_dps,gz_dps");
  if (!initialized) {
    Serial.println("# IMU not initialized");
  } else if (interruptReported) {
    Serial.println("# IMU data-ready interrupt received");
  } else {
    Serial.println("# Waiting for IMU data-ready interrupt");
  }
}

void startLedAlert(unsigned long now) {
  alertStartMs = now;
  lastLedToggleMs = now - kLedBlinkMs;
  alertActive = true;
}

void pollLedAlert(unsigned long now) {
  if (alertActive && now - alertStartMs >= kLedAlertMs) {
    alertActive = false;
  }
  if (!alertActive) {
    digitalWrite(LED_RED, HIGH);
    ledOn = false;
    return;
  }
  if (now - lastLedToggleMs >= kLedBlinkMs) {
    ledOn = !ledOn;
    digitalWrite(LED_RED, ledOn ? LOW : HIGH);
    lastLedToggleMs = now;
  }
}
}  // namespace

void setup() {
  Serial.begin(115200);
  BleTest::begin();
  digitalWrite(LED_RED, HIGH);
  pinMode(LED_RED, OUTPUT);
  // Both sensors run at a nominal 52 Hz; units are g and degrees per second.
  ImuSampling::imu.settings.accelRange = 2;
  ImuSampling::imu.settings.accelSampleRate = 52;
  ImuSampling::imu.settings.accelBandWidth = 400;
  ImuSampling::imu.settings.gyroRange = 245;
  ImuSampling::imu.settings.gyroSampleRate = 52;
  pinMode(PIN_LSM6DS3TR_C_INT1, INPUT);
  attachInterrupt(digitalPinToInterrupt(PIN_LSM6DS3TR_C_INT1),
                  onImuDataReady, RISING);
  // Unsigned subtraction makes the first initialization attempt immediate.
  lastAttemptMs = millis() - kRetryMs;
}

void loop() {
  BleTest::poll();
  const unsigned long ledNow = millis();
  pollLedAlert(ledNow);
  const bool connected = static_cast<bool>(Serial);
  if (connected && !serialConnected) {
    printStreamInfo();
  }
  serialConnected = connected;
  while (Serial.available()) {
    if (Serial.read() == '?') printStreamInfo();
  }

  const unsigned long now = millis();
  if (!initialized) {
    MotionFft::reset();
    if (now - lastAttemptMs >= kRetryMs) {
      lastAttemptMs = now;
      initialized = ImuSampling::initialize();
      BleTest::setImuReady(initialized);
      if (initialized) {
        lastSampleMs = now;
        awaitingPair = digitalRead(PIN_LSM6DS3TR_C_INT1) == HIGH;
        interruptReported = false;
        Serial.println("# IMU initialized");
      } else {
        Serial.println("# ERROR: IMU initialization failed; retrying");
      }
    }
    delay(2);
    return;
  }

  // Copy and clear atomically so an interrupt cannot be lost between the two.
  noInterrupts();
  const bool signaled = interruptPending;
  interruptPending = false;
  interrupts();
  if (signaled && !interruptReported) {
    Serial.println("# IMU data-ready interrupt received");
    interruptReported = true;
  }

  if (signaled || awaitingPair) {
    uint8_t status;
    if (!ImuSampling::readRegisters(LSM6DS3_ACC_GYRO_STATUS_REG, &status, 1)) {
      Serial.println("# ERROR: IMU status read failed; reinitializing");
      initialized = false;
      BleTest::setImuReady(false);
    // Both data-ready bits must be set; this does not guarantee simultaneous
    // acquisition or retain samples overwritten before they are read.
    } else if ((status & 0x03) == 0x03) {
      uint8_t data[12];
      if (ImuSampling::readRegisters(LSM6DS3_ACC_GYRO_OUTX_L_G, data, sizeof(data))) {
        lastSampleMs = millis();  // Read time, not the sensor's acquisition time.
        awaitingPair = digitalRead(PIN_LSM6DS3TR_C_INT1) == HIGH;
        ImuSampling::printSample(data, lastSampleMs);
        const MotionFft::Result result =
            MotionFft::addSample(data, lastSampleMs);
        if (result.windowReady) {
          BleTest::sendMotionStats(
              result.accelPeakHz, result.accelRms, result.gyroPeakHz,
              result.gyroRms, result.detected);
          if (result.detected) {
            startLedAlert(lastSampleMs);
            Serial.println(
                "# ALERT: possible seizure-like motion; blinking red LED");
          }
        }
      } else {
        Serial.println("# ERROR: IMU sample read failed; reinitializing");
        initialized = false;
        BleTest::setImuReady(false);
      }
    } else {
      // One sensor may become ready before the other, while INT1 stays high.
      awaitingPair = (status & 0x03) != 0;
    }
  }
  if (initialized && millis() - lastSampleMs >= kRetryMs) {
    Serial.println("# ERROR: IMU samples or interrupt stalled; reinitializing");
    initialized = false;
    BleTest::setImuReady(false);
  }
  delay(1);
}

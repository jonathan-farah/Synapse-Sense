#include "ble_test.h"

#include <Arduino.h>
#include <bluefruit.h>

namespace BleTest {
namespace {
BLEService service("c37b0001-a613-4c9b-a137-9e2d03d0f181");
BLECharacteristic status("c37b0002-a613-4b9b-a137-9e2d03d0f181");
BLECharacteristic command("c37b0003-a613-4b9b-a137-9e2d03d0f181");
BLECharacteristic event("c37b0004-a613-4b9b-a137-9e2d03d0f181");

bool active = false;
volatile unsigned int sentCount = 0;
volatile unsigned int invalidCount = 0;
volatile unsigned int notSubscribedCount = 0;
volatile unsigned int failedCount = 0;
unsigned int statsSentCount = 0;
unsigned int statsNotSubscribedCount = 0;
unsigned int statsFailedCount = 0;

void onCommand(uint16_t connection, BLECharacteristic *, uint8_t *data,
               uint16_t length) {
  enum class Result { Sent, Invalid, NotSubscribed, Failed };
  Result result;
  if (length != 1 || data[0] != 0x01) {
    result = Result::Invalid;
  } else if (!event.notifyEnabled(connection)) {
    result = Result::NotSubscribed;
  } else {
    result = event.notify(connection, "TEST ONLY") ? Result::Sent : Result::Failed;
  }

  // Bluefruit callbacks run in a separate task; serial output stays in loop().
  taskENTER_CRITICAL();
  switch (result) {
    case Result::Sent: ++sentCount; break;
    case Result::Invalid: ++invalidCount; break;
    case Result::NotSubscribed: ++notSubscribedCount; break;
    case Result::Failed: ++failedCount; break;
  }
  taskEXIT_CRITICAL();
}
}

bool begin() {
  if (!Bluefruit.begin(1, 0)) {
    Serial.println("# BLE ERROR: Bluefruit initialization failed");
    return false;
  }
  Bluefruit.autoConnLed(false);
  Bluefruit.setName("XIAO-SYNAP-SENSOR");
  if (service.begin() != ERROR_NONE) {
    Serial.println("# BLE ERROR: service initialization failed");
    return false;
  }

  status.setProperties(CHR_PROPS_READ);
  status.setPermission(SECMODE_OPEN, SECMODE_NO_ACCESS);
  status.setMaxLen(20);
  if (status.begin() != ERROR_NONE || status.write("IMU_NOT_READY") != 13) {
    Serial.println("# BLE ERROR: status initialization failed");
    return false;
  }

  command.setProperties(CHR_PROPS_WRITE);
  command.setPermission(SECMODE_NO_ACCESS, SECMODE_OPEN);
  command.setFixedLen(1);
  command.setWriteCallback(onCommand);
  if (command.begin() != ERROR_NONE) {
    Serial.println("# BLE ERROR: command initialization failed");
    return false;
  }

  event.setProperties(CHR_PROPS_NOTIFY);
  event.setPermission(SECMODE_OPEN, SECMODE_NO_ACCESS);
  event.setMaxLen(20);
  if (event.begin() != ERROR_NONE) {
    Serial.println("# BLE ERROR: notification initialization failed");
    return false;
  }

  if (!Bluefruit.Advertising.addFlags(BLE_GAP_ADV_FLAGS_LE_ONLY_GENERAL_DISC_MODE) ||
      !Bluefruit.Advertising.addService(service) || !Bluefruit.ScanResponse.addName()) {
    Serial.println("# BLE ERROR: advertising data setup failed");
    return false;
  }
  Bluefruit.Advertising.restartOnDisconnect(true);
  Bluefruit.Advertising.setInterval(32, 244);
  Bluefruit.Advertising.setFastTimeout(30);
  if (!Bluefruit.Advertising.start(0)) {
    Serial.println("# BLE ERROR: advertising failed");
    return false;
  }
  active = true;
  Serial.println("# BLE test service advertising");
  return true;
}

void setImuReady(bool ready) {
  if (!active) return;
  const char *value = ready ? "IMU_READY" : "IMU_NOT_READY";
  const uint16_t expectedLength = ready ? 9 : 13;
  if (status.write(value) != expectedLength) {
    Serial.println("# BLE ERROR: status update failed");
  }
}

void sendMotionStats(float accelPeakHz, float accelRmsG, float gyroPeakHz,
                     float gyroRmsDps, bool detected) {
  if (!active) return;
  if (!event.notifyEnabled()) {
    ++statsNotSubscribedCount;
    return;
  }

  // Fixed 18-byte little-endian v1 packet:
  // version:u8, detected:u8, accelPeak:f32, accelRms:f32,
  // gyroPeak:f32, gyroRms:f32.
  uint8_t packet[18];
  packet[0] = 1;
  packet[1] = detected ? 1 : 0;
  memcpy(packet + 2, &accelPeakHz, sizeof(accelPeakHz));
  memcpy(packet + 6, &accelRmsG, sizeof(accelRmsG));
  memcpy(packet + 10, &gyroPeakHz, sizeof(gyroPeakHz));
  memcpy(packet + 14, &gyroRmsDps, sizeof(gyroRmsDps));
  if (event.notify(packet, sizeof(packet))) {
    ++statsSentCount;
  } else {
    ++statsFailedCount;
  }
}

void poll() {
  if (!active) return;
  taskENTER_CRITICAL();
  const unsigned int sent = sentCount;
  const unsigned int invalid = invalidCount;
  const unsigned int notSubscribed = notSubscribedCount;
  const unsigned int failed = failedCount;
  sentCount = invalidCount = notSubscribedCount = failedCount = 0;
  taskEXIT_CRITICAL();

  if (sent) {
    Serial.print("# BLE test notifications sent: ");
    Serial.println(sent);
  }
  if (invalid) {
    Serial.print("# BLE ERROR: invalid test commands: ");
    Serial.println(invalid);
  }
  if (notSubscribed) {
    Serial.print("# BLE ERROR: notifications not enabled: ");
    Serial.println(notSubscribed);
  }
  if (failed) {
    Serial.print("# BLE ERROR: test notification send failures: ");
    Serial.println(failed);
  }
  if (statsSentCount) {
    Serial.print("# BLE motion statistics sent: ");
    Serial.println(statsSentCount);
    statsSentCount = 0;
  }
  if (statsNotSubscribedCount) {
    Serial.print("# BLE motion statistics skipped; notifications not enabled: ");
    Serial.println(statsNotSubscribedCount);
    statsNotSubscribedCount = 0;
  }
  if (statsFailedCount) {
    Serial.print("# BLE ERROR: motion statistics send failures: ");
    Serial.println(statsFailedCount);
    statsFailedCount = 0;
  }
}
}

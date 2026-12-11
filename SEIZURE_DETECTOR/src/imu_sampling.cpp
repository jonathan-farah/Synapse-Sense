#include "imu_sampling.h"

#include <Wire.h>

namespace ImuSampling {
namespace {
constexpr uint8_t kImuAddress = 0x6A;
}

LSM6DS3 imu(I2C_MODE, kImuAddress);

namespace {
bool writeRegister(uint8_t reg, uint8_t value) {
  Wire1.beginTransmission(kImuAddress);
  Wire1.write(reg);
  Wire1.write(value);
  return Wire1.endTransmission() == 0;
}
}

bool readRegisters(uint8_t reg, uint8_t *data, uint8_t count) {
  // The library's block-read helper does not report a short I2C read.
  Wire1.beginTransmission(kImuAddress);
  Wire1.write(reg);
  if (Wire1.endTransmission(false) != 0 ||
      Wire1.requestFrom(kImuAddress, count) != count) {
    return false;
  }
  for (uint8_t i = 0; i < count; ++i) {
    if (!Wire1.available()) return false;
    data[i] = Wire1.read();
  }
  return true;
}

bool initialize() {
  uint8_t id;
  if (imu.begin() != IMU_SUCCESS ||
      !readRegisters(LSM6DS3_ACC_GYRO_WHO_AM_I_REG, &id, 1) || id != 0x6A) {
    return false;
  }

  const uint8_t dataReady = LSM6DS3_ACC_GYRO_INT1_DRDY_XL_ENABLED |
                            LSM6DS3_ACC_GYRO_INT1_DRDY_G_ENABLED;
  uint8_t controls[3];
  uint8_t interruptControl;
  // 0x44 enables block-data update and register auto-increment. Read back the
  // settings because the library's begin() does not report configuration writes.
  return writeRegister(LSM6DS3_ACC_GYRO_CTRL3_C, 0x44) &&
         writeRegister(LSM6DS3_ACC_GYRO_INT1_CTRL, dataReady) &&
         readRegisters(LSM6DS3_ACC_GYRO_CTRL1_XL, controls, sizeof(controls)) &&
         readRegisters(LSM6DS3_ACC_GYRO_INT1_CTRL, &interruptControl, 1) &&
         controls[0] == 0x30 && controls[1] == 0x30 &&
         controls[2] == 0x44 && interruptControl == dataReady;
}

int16_t sampleValue(const uint8_t *bytes) {
  // Each axis is a signed 16-bit value stored low byte first.
  return static_cast<int16_t>(static_cast<uint16_t>(bytes[0]) |
                              (static_cast<uint16_t>(bytes[1]) << 8));
}

void printSample(const uint8_t *data, unsigned long timestamp) {
  // The IMU returns gyro before accelerometer; CSV outputs acceleration first.
  Serial.print(timestamp);
  for (uint8_t i = 6; i < 12; i += 2) {
    Serial.print(',');
    Serial.print(imu.calcAccel(sampleValue(data + i)), 4);
  }
  for (uint8_t i = 0; i < 6; i += 2) {
    Serial.print(',');
    Serial.print(imu.calcGyro(sampleValue(data + i)), 3);
  }
  Serial.println();
}
}

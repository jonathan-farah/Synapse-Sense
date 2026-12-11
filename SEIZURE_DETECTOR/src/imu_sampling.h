#pragma once

#include <Arduino.h>
#include <LSM6DS3.h>

namespace ImuSampling {
extern LSM6DS3 imu;

bool initialize();
bool readRegisters(uint8_t reg, uint8_t *data, uint8_t count);
int16_t sampleValue(const uint8_t *bytes);
void printSample(const uint8_t *data, unsigned long timestamp);
}

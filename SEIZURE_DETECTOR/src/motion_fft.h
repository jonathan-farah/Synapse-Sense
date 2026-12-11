#pragma once

#include <Arduino.h>

namespace MotionFft {
struct Result {
  bool windowReady = false;
  bool detected = false;
  float accelPeakHz = 0.0f;
  float gyroPeakHz = 0.0f;
  float accelRms = 0.0f;
  float gyroRms = 0.0f;
};

void reset();
Result addSample(const uint8_t *data, unsigned long timestamp);
}

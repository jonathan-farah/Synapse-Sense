#pragma once

namespace BleTest {
bool begin();
void setImuReady(bool ready);
void sendMotionStats(float accelPeakHz, float accelRmsG, float gyroPeakHz,
                     float gyroRmsDps, bool detected);
void poll();
}

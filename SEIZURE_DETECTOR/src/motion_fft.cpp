#include "motion_fft.h"

#include "imu_sampling.h"
#include <arduinoFFT.h>

namespace MotionFft {
namespace {
constexpr uint16_t kFftSamples = 128;
constexpr unsigned long kMaxSampleGapMs = 30;
constexpr float kMinMotionHz = 3.0f;
constexpr float kMaxMotionHz = 12.0f;
constexpr float kMinAccelRmsG = 0.15f;
constexpr float kMinGyroRmsDps = 25.0f;
constexpr float kMaxSensorPeakDifferenceHz = 0.8f;
constexpr float kMinPeakProminence = 4.0f;
constexpr uint8_t kRequiredMatchingWindows = 2;

float accelReal[kFftSamples];
float accelImag[kFftSamples];
float gyroReal[kFftSamples];
float gyroImag[kFftSamples];
float accelSum = 0.0f;
float accelSumSquares = 0.0f;
float gyroSum = 0.0f;
float gyroSumSquares = 0.0f;
uint16_t fftCount = 0;
unsigned long fftStartMs = 0;
unsigned long fftPreviousMs = 0;
uint8_t matchingWindows = 0;

struct SpectrumResult {
  float peakHz;
  float prominence;
};

bool nearSaturation(const int16_t *values, uint8_t count) {
  for (uint8_t i = 0; i < count; ++i) {
    if (values[i] >= 32760 || values[i] <= -32760) return true;
  }
  return false;
}

float rms(float sum, float sumSquares) {
  const float mean = sum / kFftSamples;
  const float variance = (sumSquares / kFftSamples) - (mean * mean);
  return sqrtf(max(0.0f, variance));
}

SpectrumResult dominantFrequency(float *real, float *imag, float sampleRate) {
  ArduinoFFT<float> fft(real, imag, kFftSamples, sampleRate);
  fft.dcRemoval();
  fft.windowing(FFTWindow::Hann, FFTDirection::Forward);
  fft.compute(FFTDirection::Forward);
  fft.complexToMagnitude();

  uint16_t peakBin = 1;
  float spectrumSum = real[1];
  const float binHz = sampleRate / kFftSamples;
  const uint16_t lastBin = kFftSamples / 2;
  for (uint16_t i = 2; i <= lastBin; ++i) {
    spectrumSum += real[i];
    if (real[i] > real[peakBin]) peakBin = i;
  }
  const float averageMagnitude =
      (spectrumSum - real[peakBin]) / (lastBin - 1);
  return {
      peakBin * binHz,
      averageMagnitude > 0.0f ? real[peakBin] / averageMagnitude
                             : 0.0f,
  };
}
}

void reset() {
  fftCount = 0;
  accelSum = 0.0f;
  accelSumSquares = 0.0f;
  gyroSum = 0.0f;
  gyroSumSquares = 0.0f;
  matchingWindows = 0;
}

Result addSample(const uint8_t *data, unsigned long timestamp) {
  const int16_t gyro[3] = {
      ImuSampling::sampleValue(data),
      ImuSampling::sampleValue(data + 2),
      ImuSampling::sampleValue(data + 4),
  };
  const int16_t accel[3] = {
      ImuSampling::sampleValue(data + 6),
      ImuSampling::sampleValue(data + 8),
      ImuSampling::sampleValue(data + 10),
  };
  if (nearSaturation(accel, 3) || nearSaturation(gyro, 3)) {
    reset();
    Serial.println("# MOTION window discarded: IMU near saturation");
    return {};
  }

  if (fftCount > 0) {
    const unsigned long gap = timestamp - fftPreviousMs;
    if (gap == 0 || gap > kMaxSampleGapMs) {
      reset();
      Serial.println("# MOTION window discarded: sample timing gap");
    }
  }
  if (fftCount == 0) {
    fftStartMs = timestamp;
    accelSum = 0.0f;
    accelSumSquares = 0.0f;
    gyroSum = 0.0f;
    gyroSumSquares = 0.0f;
  }
  fftPreviousMs = timestamp;

  const float ax = ImuSampling::imu.calcAccel(accel[0]);
  const float ay = ImuSampling::imu.calcAccel(accel[1]);
  const float az = ImuSampling::imu.calcAccel(accel[2]);
  const float gx = ImuSampling::imu.calcGyro(gyro[0]);
  const float gy = ImuSampling::imu.calcGyro(gyro[1]);
  const float gz = ImuSampling::imu.calcGyro(gyro[2]);
  const float accelMagnitude = sqrtf(ax * ax + ay * ay + az * az);
  const float gyroMagnitude = sqrtf(gx * gx + gy * gy + gz * gz);

  accelReal[fftCount] = accelMagnitude;
  accelImag[fftCount] = 0.0f;
  gyroReal[fftCount] = gyroMagnitude;
  gyroImag[fftCount] = 0.0f;
  accelSum += accelMagnitude;
  accelSumSquares += accelMagnitude * accelMagnitude;
  gyroSum += gyroMagnitude;
  gyroSumSquares += gyroMagnitude * gyroMagnitude;
  ++fftCount;
  if (fftCount < kFftSamples) return {};
  fftCount = 0;

  const unsigned long elapsedMs = timestamp - fftStartMs;
  if (elapsedMs < 2000 || elapsedMs > 3000) {
    Serial.println("# MOTION window discarded: duration outside 2-3 seconds");
    return {};
  }
  const float sampleRate = 1000.0f * (kFftSamples - 1) / elapsedMs;
  const float accelRmsValue = rms(accelSum, accelSumSquares);
  const float gyroRmsValue = rms(gyroSum, gyroSumSquares);
  const SpectrumResult accelSpectrum =
      dominantFrequency(accelReal, accelImag, sampleRate);
  const SpectrumResult gyroSpectrum =
      dominantFrequency(gyroReal, gyroImag, sampleRate);
  const bool windowMatches =
      accelRmsValue >= kMinAccelRmsG &&
      gyroRmsValue >= kMinGyroRmsDps &&
      accelSpectrum.peakHz >= kMinMotionHz &&
      accelSpectrum.peakHz <= kMaxMotionHz &&
      gyroSpectrum.peakHz >= kMinMotionHz &&
      gyroSpectrum.peakHz <= kMaxMotionHz &&
      fabsf(accelSpectrum.peakHz - gyroSpectrum.peakHz) <=
          kMaxSensorPeakDifferenceHz &&
      accelSpectrum.prominence >= kMinPeakProminence &&
      gyroSpectrum.prominence >= kMinPeakProminence;
  if (windowMatches) {
    if (matchingWindows < kRequiredMatchingWindows) ++matchingWindows;
  } else {
    matchingWindows = 0;
  }
  const bool detected = matchingWindows >= kRequiredMatchingWindows;

  Serial.print("# MOTION,start_ms=");
  Serial.print(fftStartMs);
  Serial.print(",end_ms=");
  Serial.print(timestamp);
  Serial.print(",rate_hz=");
  Serial.print(sampleRate, 2);
  Serial.print(",accel_peak_hz=");
  Serial.print(accelSpectrum.peakHz, 3);
  Serial.print(",accel_peak_prominence=");
  Serial.print(accelSpectrum.prominence, 2);
  Serial.print(",accel_rms_g=");
  Serial.print(accelRmsValue, 3);
  Serial.print(",gyro_peak_hz=");
  Serial.print(gyroSpectrum.peakHz, 3);
  Serial.print(",gyro_peak_prominence=");
  Serial.print(gyroSpectrum.prominence, 2);
  Serial.print(",gyro_rms_dps=");
  Serial.print(gyroRmsValue, 3);
  Serial.print(",window_match=");
  Serial.print(windowMatches ? 1 : 0);
  Serial.print(",consecutive_windows=");
  Serial.print(matchingWindows);
  Serial.print(",detected=");
  Serial.println(detected ? 1 : 0);

  Result result;
  result.windowReady = true;
  result.detected = detected;
  result.accelPeakHz = accelSpectrum.peakHz;
  result.gyroPeakHz = gyroSpectrum.peakHz;
  result.accelRms = accelRmsValue;
  result.gyroRms = gyroRmsValue;
  return result;
}
}

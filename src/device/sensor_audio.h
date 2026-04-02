#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

#include "config.h"

namespace ares {

struct AudioReading {
  bool calibrated = false;
  int raw = 0;
  float baseline = 0.0F;
  float sigma = 0.0F;
  int threshold = 0;
  bool peakDetected = false;
  uint8_t peakCountWindow = 0;
};

class AudioSensor {
 public:
  explicit AudioSensor(const SensorConfig& config);

  bool begin(int analogPin, uint32_t nowMs);
  AudioReading sample(uint32_t nowMs);
  void updateConfig(const SensorConfig& config, uint32_t nowMs);

 private:
  void resetCalibration(uint32_t nowMs);
  void appendPeak(uint32_t nowMs);
  uint8_t countPeaksInWindow(uint32_t nowMs) const;

  SensorConfig config_;
  int analogPin_ = -1;
  uint32_t calibrationStartedAtMs_ = 0;
  uint32_t lastPeakAtMs_ = 0;
  bool calibrated_ = false;
  std::size_t calibrationSamples_ = 0;
  float mean_ = 0.0F;
  float m2_ = 0.0F;
  std::array<uint32_t, 16> recentPeaks_ {};
  std::size_t nextPeakIndex_ = 0;
};

}  // namespace ares

#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

#include "config.h"

namespace ares {

struct AudioReading {
  bool calibrated = true;
  bool detected = false;
  int raw = 0;
  float baseline = 0.0F;
  float sigma = 0.0F;
  int threshold = 1;
  bool peakDetected = false;
  uint8_t peakCountWindow = 0;
};

class AudioSensor {
 public:
  explicit AudioSensor(const SensorConfig& config);

  bool begin(int digitalPin, uint32_t nowMs);
  AudioReading sample(uint32_t nowMs);
  void updateConfig(const SensorConfig& config, uint32_t nowMs);

 private:
  static void handleInterrupt();

  void resetDetectionWindow(uint32_t nowMs);
  void appendPeak(uint32_t nowMs);
  uint8_t countPeaksInWindow(uint32_t nowMs) const;

  static AudioSensor* activeInstance_;

  SensorConfig config_;
  int digitalPin_ = -1;
  uint32_t lastPeakAtMs_ = 0;
  bool lastDetected_ = false;
  volatile uint32_t pendingInterruptPeaks_ = 0;
  volatile uint32_t lastInterruptAtUs_ = 0;
  bool interruptAttached_ = false;
  std::array<uint32_t, 16> recentPeaks_ {};
  std::size_t nextPeakIndex_ = 0;
};

}  // namespace ares

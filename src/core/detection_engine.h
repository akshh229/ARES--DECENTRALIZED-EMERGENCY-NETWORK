#pragma once

#include "config.h"
#include "core/ares_types.h"

namespace ares {

class DetectionEngine {
 public:
  explicit DetectionEngine(DetectionConfig config);

  void updateConfig(const DetectionConfig& config);
  DetectionResult evaluate(const SensorSnapshot& snapshot);
  SystemState currentState() const;

 private:
  DetectionConfig config_;
  SystemState currentState_ = SystemState::Normal;
  SystemState pendingState_ = SystemState::Normal;
  uint8_t pendingCycles_ = 0;
  uint8_t weakThermalStreak_ = 0;
  uint8_t strongThermalStreak_ = 0;
  uint32_t anomalyStartMs_ = 0;
  uint32_t lastElevatedAtMs_ = 0;
};

}  // namespace ares

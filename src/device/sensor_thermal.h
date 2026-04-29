#pragma once

#include <string>
#include <vector>

#include "config.h"

namespace ares {

struct ThermalReading {
  bool available = false;
  bool valid = false;
  float ambientC = 0.0F;
  float objectC = 0.0F;
};

class ThermalSensor {
 public:
  explicit ThermalSensor(const SensorConfig& config);

  bool begin(int sdaPin, int sclPin);
  ThermalReading sample();
  void updateConfig(const SensorConfig& config);
  std::string diagnosticsSummary() const;
  const std::vector<uint8_t>& scannedAddresses() const;

 private:
  SensorConfig config_;
  std::vector<float> ambientSamples_;
  std::vector<float> objectSamples_;
  std::vector<uint8_t> scannedAddresses_;
  std::size_t nextIndex_ = 0;
  std::size_t sampleCount_ = 0;
  bool bufferFilled_ = false;
  bool available_ = false;
};

}  // namespace ares

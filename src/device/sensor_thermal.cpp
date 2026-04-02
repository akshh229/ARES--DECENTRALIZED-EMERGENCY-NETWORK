#include "device/sensor_thermal.h"

#include <Adafruit_MLX90614.h>
#include <Wire.h>

#include <cmath>

namespace ares {

namespace {

Adafruit_MLX90614 g_sensor;

float averageSamples(const std::vector<float>& values, const std::size_t sampleCount) {
  if (values.empty() || sampleCount == 0) {
    return 0.0F;
  }

  float total = 0.0F;
  for (std::size_t index = 0; index < sampleCount; ++index) {
    total += values[index];
  }

  return total / static_cast<float>(sampleCount);
}

}  // namespace

ThermalSensor::ThermalSensor(const SensorConfig& config) : config_(config) {
  ambientSamples_.assign(config_.thermalSmoothingWindow, 0.0F);
  objectSamples_.assign(config_.thermalSmoothingWindow, 0.0F);
}

bool ThermalSensor::begin(const int sdaPin, const int sclPin) {
  Wire.begin(sdaPin, sclPin);
  available_ = g_sensor.begin();
  return available_;
}

ThermalReading ThermalSensor::sample() {
  ThermalReading reading;
  reading.available = available_;
  if (!available_) {
    return reading;
  }

  const float ambient = g_sensor.readAmbientTempC();
  const float object = g_sensor.readObjectTempC();
  if (std::isnan(ambient) || std::isnan(object)) {
    return reading;
  }

  ambientSamples_[nextIndex_] = ambient;
  objectSamples_[nextIndex_] = object;
  sampleCount_ = std::min<std::size_t>(sampleCount_ + 1, ambientSamples_.size());
  nextIndex_ = (nextIndex_ + 1) % ambientSamples_.size();
  if (nextIndex_ == 0) {
    bufferFilled_ = true;
  }

  reading.valid = true;
  reading.ambientC = averageSamples(ambientSamples_, sampleCount_);
  reading.objectC = averageSamples(objectSamples_, sampleCount_);
  return reading;
}

void ThermalSensor::updateConfig(const SensorConfig& config) {
  if (config.thermalSmoothingWindow == config_.thermalSmoothingWindow) {
    config_ = config;
    return;
  }

  config_ = config;
  ambientSamples_.assign(config_.thermalSmoothingWindow, 0.0F);
  objectSamples_.assign(config_.thermalSmoothingWindow, 0.0F);
  nextIndex_ = 0;
  sampleCount_ = 0;
  bufferFilled_ = false;
}

}  // namespace ares

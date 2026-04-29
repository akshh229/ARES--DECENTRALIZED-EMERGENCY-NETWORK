#include "device/sensor_thermal.h"

#include <Arduino.h>
#include <Adafruit_MLX90614.h>
#include <Wire.h>

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace ares {

namespace {

Adafruit_MLX90614 g_sensor;
constexpr uint8_t kMlx90614DefaultAddress = 0x5A;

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

std::vector<uint8_t> scanI2cBus(TwoWire& wire) {
  std::vector<uint8_t> addresses;
  for (uint8_t address = 0x03; address < 0x78; ++address) {
    wire.beginTransmission(address);
    if (wire.endTransmission() == 0) {
      addresses.push_back(address);
    }
  }

  return addresses;
}

std::string formatAddressList(const std::vector<uint8_t>& addresses) {
  if (addresses.empty()) {
    return "none";
  }

  std::string formatted;
  char buffer[8];
  for (std::size_t index = 0; index < addresses.size(); ++index) {
    if (!formatted.empty()) {
      formatted += ", ";
    }

    std::snprintf(buffer, sizeof(buffer), "0x%02X", addresses[index]);
    formatted += buffer;
  }

  return formatted;
}

std::size_t thermalWindowSize(const SensorConfig& config) {
  return std::max<std::size_t>(1, config.thermalSmoothingWindow);
}

void buildDummyThermalValues(float& ambientC, float& objectC, const uint32_t nowMs) {
  const float seconds = static_cast<float>(nowMs) / 1000.0F;
  const float ambientWave = std::sin(seconds * 1.15F) * 0.8F;
  const float objectWave = std::sin(seconds * 2.6F) * 2.2F;
  const float burstPhase = std::fmod(seconds, 9.0F);
  const float burstBoost = (burstPhase >= 4.2F && burstPhase <= 6.0F) ? 3.6F : 0.0F;

  ambientC = 24.6F + ambientWave;
  objectC = std::max(ambientC + 0.5F, ambientC + 1.5F + objectWave + burstBoost);
}

}  // namespace

ThermalSensor::ThermalSensor(const SensorConfig& config) : config_(config) {
  const std::size_t windowSize = thermalWindowSize(config_);
  ambientSamples_.assign(windowSize, 0.0F);
  objectSamples_.assign(windowSize, 0.0F);
}

bool ThermalSensor::begin(const int sdaPin, const int sclPin) {
  if (config_.useDummyThermalData) {
    scannedAddresses_.clear();
    available_ = true;
    return true;
  }

  Wire.begin(sdaPin, sclPin);
  Wire.setClock(100000);
  scannedAddresses_ = scanI2cBus(Wire);
  available_ = g_sensor.begin();
  return available_;
}

ThermalReading ThermalSensor::sample() {
  ThermalReading reading;
  reading.available = available_;
  if (!available_) {
    return reading;
  }

  float ambient = 0.0F;
  float object = 0.0F;

  if (config_.useDummyThermalData) {
    buildDummyThermalValues(ambient, object, millis());
  } else {
    ambient = g_sensor.readAmbientTempC();
    object = g_sensor.readObjectTempC();
  }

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
  if (thermalWindowSize(config) == thermalWindowSize(config_) &&
      config.useDummyThermalData == config_.useDummyThermalData) {
    config_ = config;
    return;
  }

  config_ = config;
  const std::size_t windowSize = thermalWindowSize(config_);
  ambientSamples_.assign(windowSize, 0.0F);
  objectSamples_.assign(windowSize, 0.0F);
  nextIndex_ = 0;
  sampleCount_ = 0;
  bufferFilled_ = false;
}

std::string ThermalSensor::diagnosticsSummary() const {
  if (config_.useDummyThermalData) {
    return "Dummy thermal feed enabled. Live MLX90614 reads are bypassed for fast dashboard refresh.";
  }

  const std::string addressList = formatAddressList(scannedAddresses_);
  const bool sawDefaultAddress =
      std::find(scannedAddresses_.begin(), scannedAddresses_.end(),
                kMlx90614DefaultAddress) != scannedAddresses_.end();

  if (available_) {
    return std::string("MLX90614 detected on I2C bus at 0x5A. Scan results: ") + addressList;
  }

  if (scannedAddresses_.empty()) {
    return "No I2C devices responded on SDA/SCL. Check MLX90614 power, GND, SDA, SCL, and pull-ups.";
  }

  if (!sawDefaultAddress) {
    return std::string("I2C bus is active, but no device answered at MLX90614 address 0x5A. Detected addresses: ") +
        addressList;
  }

  return std::string("A device answered at 0x5A, but MLX90614 initialization still failed. Scan results: ") +
      addressList;
}

const std::vector<uint8_t>& ThermalSensor::scannedAddresses() const {
  return scannedAddresses_;
}

}  // namespace ares

#pragma once

#include <cstddef>
#include <cstdint>
#include <string>

namespace ares {

constexpr std::size_t kEventLogCapacity = 50;
constexpr std::size_t kMaxManualNoteLength = 120;

struct NetworkConfig {
  std::string nodeId = "ares-node-01";
  std::string ssid = "ARES_NET";
  std::string password = "ARES-RESCUE";
  uint8_t wifiChannel = 1;
  uint8_t maxClients = 4;
};

struct SensorConfig {
  uint32_t thermalSampleIntervalMs = 1000;
  uint32_t audioSampleIntervalMs = 100;
  uint32_t audioCalibrationMs = 5000;
  uint32_t audioWindowMs = 5000;
  uint32_t audioPeakDebounceMs = 250;
  std::size_t thermalSmoothingWindow = 5;
  int audioMinThreshold = 250;
  float audioSigmaMultiplier = 3.0F;
};

struct DetectionConfig {
  float tempWatchDeltaC = 3.0F;
  float tempAlertDeltaC = 5.0F;
  uint8_t thermalWeakSamples = 2;
  uint8_t thermalStrongSamples = 3;
  uint8_t audioClusterPeaks = 3;
  int thermalWeakScore = 30;
  int thermalStrongScore = 50;
  int audioClusterScore = 25;
  int sustainedScore = 15;
  int combinedScore = 15;
  uint32_t sustainedAnomalyMs = 10000;
  uint8_t stateChangeConfirmCycles = 2;
  uint32_t deEscalationCooldownMs = 10000;
};

struct HardwarePins {
  int sdaPin = 21;
  int sclPin = 22;
  int audioAnalogPin = 34;
  int statusLedPin = 2;
  int buzzerPin = 4;
};

struct RuntimeConfig {
  NetworkConfig network {};
  SensorConfig sensors {};
  DetectionConfig detection {};
  HardwarePins pins {};
};

inline RuntimeConfig makeDefaultConfig() {
  return RuntimeConfig {};
}

}  // namespace ares

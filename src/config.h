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
  uint32_t thermalSampleIntervalMs = 200;
  uint32_t audioSampleIntervalMs = 10;
  uint32_t audioWindowMs = 5000;
  uint32_t audioPeakDebounceMs = 200;
  std::size_t thermalSmoothingWindow = 1;
  bool audioDigitalActiveLow = true;
  bool useDummyThermalData = true;
  bool useDummyAudioData = false;
};

struct DetectionConfig {
  float tempWatchC = 28.0F;
  float tempAlertC = 30.0F;
  uint8_t thermalWeakSamples = 1;
  uint8_t thermalStrongSamples = 1;
  uint8_t audioClusterPeaks = 3;
  int thermalWeakScore = 30;
  int thermalStrongScore = 70;
  int audioClusterScore = 70;
  int sustainedScore = 15;
  int combinedScore = 15;
  uint32_t sustainedAnomalyMs = 5000;
  uint8_t stateChangeConfirmCycles = 2;
  uint32_t deEscalationCooldownMs = 10000;
};

struct HardwarePins {
  int sdaPin = 21;
  int sclPin = 22;
  int audioDigitalPin = 32;
  int yellowLedPin = 2;
  int redLedPin = 25;
  int buzzerPin = 27;
  bool redLedInstalled = false;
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

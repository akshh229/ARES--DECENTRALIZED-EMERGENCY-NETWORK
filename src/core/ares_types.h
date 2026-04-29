#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace ares {

enum class SystemState : uint8_t {
  Normal = 0,
  Watch = 1,
  Alert = 2,
};

enum class EventType : uint8_t {
  Boot = 0,
  StateTransition = 1,
  AlertAcknowledged = 2,
  ManualCheck = 3,
  ConfigUpdated = 4,
  FaultRaised = 5,
  FaultCleared = 6,
  DispatchUpdate = 7,
};

enum class FaultCode : uint8_t {
  ThermalSensorMissing = 0,
  ThermalReadFailed = 1,
  AudioCalibrating = 2,
  FilesystemMountFailed = 3,
};

constexpr std::size_t kFaultCodeCount = 4;

struct SensorSnapshot {
  bool thermalValid = false;
  bool audioCalibrated = false;
  bool audioDetected = false;
  float ambientC = 0.0F;
  float objectC = 0.0F;
  float tempDeltaC = 0.0F;
  int audioRaw = 0;
  float audioBaseline = 0.0F;
  float audioSigma = 0.0F;
  int audioThreshold = 0;
  uint8_t audioPeakCount = 0;
  uint32_t sampledAtMs = 0;
};

struct DetectionResult {
  SystemState state = SystemState::Normal;
  int confidenceScore = 0;
  bool stateChanged = false;
  bool thermalWeakEvidence = false;
  bool thermalStrongEvidence = false;
  bool audioClusterEvidence = false;
  bool sustainedEvidence = false;
  bool combinedEvidence = false;
  uint32_t anomalyActiveMs = 0;
  uint32_t lastElevatedAtMs = 0;
};

struct DispatchStatus {
  bool active = false;
  std::string mode = "simulated";
  std::string incidentLabel = "No active incident";
  std::string targetZone = "Unassigned";
  std::string teamStatus = "pending";
  std::string droneStatus = "pending";
  uint32_t lastUpdatedAtMs = 0;
};

struct DeviceStatus {
  std::string nodeId;
  std::string ssid;
  std::string ip;
  uint32_t uptimeMs = 0;
  uint8_t clientCount = 0;
  SystemState state = SystemState::Normal;
  int confidenceScore = 0;
  bool acked = false;
  uint32_t lastAnomalyAtMs = 0;
  std::vector<std::string> faults;
  DispatchStatus dispatch;
};

struct EventRecord {
  uint32_t id = 0;
  uint32_t timestampMs = 0;
  EventType type = EventType::Boot;
  SystemState state = SystemState::Normal;
  int confidenceScore = 0;
  bool acknowledged = false;
  std::string message;
};

const char* toString(SystemState state);
const char* toString(EventType type);
const char* toString(FaultCode code);
std::string describeFault(FaultCode code);

}  // namespace ares

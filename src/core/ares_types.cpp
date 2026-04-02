#include "core/ares_types.h"

namespace ares {

const char* toString(const SystemState state) {
  switch (state) {
    case SystemState::Normal:
      return "normal";
    case SystemState::Watch:
      return "watch";
    case SystemState::Alert:
      return "alert";
  }

  return "unknown";
}

const char* toString(const EventType type) {
  switch (type) {
    case EventType::Boot:
      return "boot";
    case EventType::StateTransition:
      return "state_transition";
    case EventType::AlertAcknowledged:
      return "alert_acknowledged";
    case EventType::ManualCheck:
      return "manual_check";
    case EventType::ConfigUpdated:
      return "config_updated";
    case EventType::FaultRaised:
      return "fault_raised";
    case EventType::FaultCleared:
      return "fault_cleared";
    case EventType::DispatchUpdate:
      return "dispatch_update";
  }

  return "unknown";
}

const char* toString(const FaultCode code) {
  switch (code) {
    case FaultCode::ThermalSensorMissing:
      return "thermal_sensor_missing";
    case FaultCode::ThermalReadFailed:
      return "thermal_read_failed";
    case FaultCode::AudioCalibrating:
      return "audio_calibrating";
    case FaultCode::FilesystemMountFailed:
      return "filesystem_mount_failed";
  }

  return "unknown";
}

std::string describeFault(const FaultCode code) {
  switch (code) {
    case FaultCode::ThermalSensorMissing:
      return "MLX90614 sensor not detected on the I2C bus.";
    case FaultCode::ThermalReadFailed:
      return "Thermal sample failed or returned an invalid value.";
    case FaultCode::AudioCalibrating:
      return "Audio sensor is still calibrating its baseline.";
    case FaultCode::FilesystemMountFailed:
      return "LittleFS mount failed. Dashboard assets are unavailable.";
  }

  return "Unknown fault.";
}

}  // namespace ares

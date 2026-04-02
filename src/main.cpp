#include <Arduino.h>
#include <LittleFS.h>
#include <WiFi.h>

#include <algorithm>
#include <string>

#include "config.h"
#include "core/api_formatter.h"
#include "core/detection_engine.h"
#include "core/event_log.h"
#include "core/fault_registry.h"
#include "device/alert_manager.h"
#include "device/sensor_audio.h"
#include "device/sensor_thermal.h"
#include "device/web_server.h"

namespace ares {

namespace {

RuntimeConfig g_config = makeDefaultConfig();
FaultRegistry g_faults;
EventLog g_eventLog;
DetectionEngine g_detection(g_config.detection);
ThermalSensor g_thermal(g_config.sensors);
AudioSensor g_audio(g_config.sensors);
AlertManager g_alerts(g_config.pins.statusLedPin, g_config.pins.buzzerPin);
AresWebServer g_web;
SensorSnapshot g_snapshot {};
DetectionResult g_detectionResult {};
DispatchStatus g_dispatch {};
bool g_alertAcknowledged = false;
uint32_t g_lastThermalSampleAtMs = 0;
uint32_t g_lastAudioSampleAtMs = 0;
uint32_t g_teamDispatchRequestedAtMs = 0;
uint32_t g_droneDispatchRequestedAtMs = 0;

void logFaultChange(const FaultCode code, const bool active, const uint32_t nowMs) {
  if (!g_faults.set(code, active)) {
    return;
  }

  g_eventLog.append(active ? EventType::FaultRaised : EventType::FaultCleared,
                    g_detection.currentState(), g_detectionResult.confidenceScore,
                    describeFault(code), g_alertAcknowledged, nowMs);
}

DeviceStatus buildStatus() {
  DeviceStatus status;
  status.nodeId = g_config.network.nodeId;
  status.ssid = g_config.network.ssid;
  status.ip = WiFi.softAPIP().toString().c_str();
  status.uptimeMs = millis();
  status.clientCount = static_cast<uint8_t>(WiFi.softAPgetStationNum());
  status.state = g_detectionResult.state;
  status.confidenceScore = g_detectionResult.confidenceScore;
  status.acked = g_alertAcknowledged;
  status.lastAnomalyAtMs = g_detectionResult.lastElevatedAtMs;
  status.faults = g_faults.activeFaults();
  status.dispatch = g_dispatch;
  return status;
}

void logDispatchUpdate(const std::string& message, const uint32_t nowMs) {
  g_dispatch.lastUpdatedAtMs = nowMs;
  g_eventLog.append(EventType::DispatchUpdate, g_detectionResult.state,
                    g_detectionResult.confidenceScore, message, g_alertAcknowledged, nowMs);
}

void resetDispatchForIncident(const uint32_t nowMs) {
  g_dispatch.active = true;
  g_dispatch.mode = "simulated";
  g_dispatch.incidentLabel = "Alert-level anomaly requires responder review";
  g_dispatch.targetZone = std::string("Node ") + g_config.network.nodeId;
  g_dispatch.teamStatus = "pending";
  g_dispatch.droneStatus = "pending";
  g_dispatch.lastUpdatedAtMs = nowMs;
  g_teamDispatchRequestedAtMs = 0;
  g_droneDispatchRequestedAtMs = 0;
  logDispatchUpdate("Response workflow armed for the current incident.", nowMs);
}

void advanceDispatchWorkflow(const uint32_t nowMs) {
  if (!g_dispatch.active) {
    return;
  }

  if (g_dispatch.teamStatus == "requested" &&
      nowMs - g_teamDispatchRequestedAtMs >= 15000) {
    g_dispatch.teamStatus = "enroute";
    logDispatchUpdate("Rescue team marked en route.", nowMs);
  } else if (g_dispatch.teamStatus == "enroute" &&
             nowMs - g_teamDispatchRequestedAtMs >= 45000) {
    g_dispatch.teamStatus = "onsite";
    logDispatchUpdate("Rescue team marked on site.", nowMs);
  }

  if (g_dispatch.droneStatus == "requested" &&
      nowMs - g_droneDispatchRequestedAtMs >= 5000) {
    g_dispatch.droneStatus = "airborne";
    logDispatchUpdate("Relief drone marked airborne.", nowMs);
  } else if (g_dispatch.droneStatus == "airborne" &&
             nowMs - g_droneDispatchRequestedAtMs >= 20000) {
    g_dispatch.droneStatus = "delivering";
    logDispatchUpdate("Relief drone marked delivering supplies.", nowMs);
  } else if (g_dispatch.droneStatus == "delivering" &&
             nowMs - g_droneDispatchRequestedAtMs >= 45000) {
    g_dispatch.droneStatus = "complete";
    logDispatchUpdate("Relief drone delivery marked complete.", nowMs);
  }
}

bool requestTeamDispatch(std::string& error) {
  if (!g_dispatch.active) {
    error = "No active incident to dispatch against.";
    return false;
  }

  if (g_dispatch.teamStatus != "pending") {
    error = "Rescue team already requested for this incident.";
    return false;
  }

  g_dispatch.teamStatus = "requested";
  g_teamDispatchRequestedAtMs = millis();
  logDispatchUpdate("Rescue team requested from dashboard.", g_teamDispatchRequestedAtMs);
  return true;
}

bool requestDroneDispatch(std::string& error) {
  if (!g_dispatch.active) {
    error = "No active incident to dispatch against.";
    return false;
  }

  if (g_dispatch.droneStatus != "pending") {
    error = "Relief drone already requested for this incident.";
    return false;
  }

  g_dispatch.droneStatus = "requested";
  g_droneDispatchRequestedAtMs = millis();
  logDispatchUpdate("Relief drone requested from dashboard.", g_droneDispatchRequestedAtMs);
  return true;
}

void applyConfig(const RuntimeConfig& updatedConfig) {
  const uint32_t nowMs = millis();
  g_config = updatedConfig;
  g_detection.updateConfig(g_config.detection);
  g_thermal.updateConfig(g_config.sensors);
  g_audio.updateConfig(g_config.sensors, nowMs);
  g_eventLog.append(EventType::ConfigUpdated, g_detection.currentState(),
                    g_detectionResult.confidenceScore, "Runtime detection config updated.",
                    g_alertAcknowledged, nowMs);
}

void updateSnapshotFromThermal(const ThermalReading& reading) {
  g_snapshot.thermalValid = reading.valid;
  g_snapshot.ambientC = reading.ambientC;
  g_snapshot.objectC = reading.objectC;
  g_snapshot.tempDeltaC = reading.objectC - reading.ambientC;
}

void updateSnapshotFromAudio(const AudioReading& reading, const uint32_t nowMs) {
  g_snapshot.audioCalibrated = reading.calibrated;
  g_snapshot.audioRaw = reading.raw;
  g_snapshot.audioBaseline = reading.baseline;
  g_snapshot.audioSigma = reading.sigma;
  g_snapshot.audioThreshold = reading.threshold;
  g_snapshot.audioPeakCount = reading.peakCountWindow;
  g_snapshot.sampledAtMs = nowMs;
}

void handleDetectionResult(const DetectionResult& previous, const uint32_t nowMs) {
  if (g_detectionResult.state == SystemState::Alert &&
      previous.state != SystemState::Alert) {
    g_alertAcknowledged = false;
    resetDispatchForIncident(nowMs);
  }

  if (!g_detectionResult.stateChanged) {
    return;
  }

  const std::string message = std::string("State changed from ") + toString(previous.state) +
      " to " + toString(g_detectionResult.state) + ".";

  g_eventLog.append(EventType::StateTransition, g_detectionResult.state,
                    g_detectionResult.confidenceScore, message, g_alertAcknowledged, nowMs);
}

}  // namespace

}  // namespace ares

void setup() {
  using namespace ares;

  Serial.begin(115200);
  delay(300);

  const uint32_t nowMs = millis();
  g_eventLog.append(EventType::Boot, SystemState::Normal, 0,
                    "ARES-Net node boot sequence started.", false, nowMs);

  if (!LittleFS.begin(false)) {
    logFaultChange(FaultCode::FilesystemMountFailed, true, nowMs);
  }

  if (!g_thermal.begin(g_config.pins.sdaPin, g_config.pins.sclPin)) {
    logFaultChange(FaultCode::ThermalSensorMissing, true, nowMs);
  }

  g_audio.begin(g_config.pins.audioAnalogPin, nowMs);
  logFaultChange(FaultCode::AudioCalibrating, true, nowMs);

  WiFi.mode(WIFI_AP);
  WiFi.softAP(g_config.network.ssid.c_str(), g_config.network.password.c_str(),
              g_config.network.wifiChannel, 0, g_config.network.maxClients);

  g_alerts.begin();
  g_web.begin({
      buildStatus,
      []() { return g_detectionResult; },
      []() { return g_snapshot; },
      [](const std::size_t limit) { return g_eventLog.recent(limit); },
      []() { return g_config; },
      [](const RuntimeConfig& updated, std::string&) {
        applyConfig(updated);
        return true;
      },
      []() {
        g_alertAcknowledged = true;
        g_eventLog.append(EventType::AlertAcknowledged, g_detectionResult.state,
                          g_detectionResult.confidenceScore,
                          "Alert acknowledged from the local dashboard.", true, millis());
      },
      [](const std::string& note) {
        const std::string message = note.empty()
            ? "Area checked by rescue team."
            : std::string("Area checked: ") + note.substr(0, kMaxManualNoteLength);
        g_eventLog.append(EventType::ManualCheck, g_detectionResult.state,
                          g_detectionResult.confidenceScore, message, g_alertAcknowledged,
                          millis());
      },
      [](std::string& error) { return requestTeamDispatch(error); },
      [](std::string& error) { return requestDroneDispatch(error); },
  });

  g_eventLog.append(EventType::Boot, SystemState::Normal, 0,
                    std::string("SoftAP online at ") +
                        WiFi.softAPIP().toString().c_str(),
                    false, millis());
}

void loop() {
  using namespace ares;

  const uint32_t nowMs = millis();

  if (nowMs - g_lastThermalSampleAtMs >= g_config.sensors.thermalSampleIntervalMs) {
    g_lastThermalSampleAtMs = nowMs;
    const ThermalReading thermal = g_thermal.sample();
    logFaultChange(FaultCode::ThermalReadFailed,
                   thermal.available && !thermal.valid, nowMs);
    updateSnapshotFromThermal(thermal);
  }

  if (nowMs - g_lastAudioSampleAtMs >= g_config.sensors.audioSampleIntervalMs) {
    g_lastAudioSampleAtMs = nowMs;
    const AudioReading audio = g_audio.sample(nowMs);
    logFaultChange(FaultCode::AudioCalibrating, !audio.calibrated, nowMs);
    updateSnapshotFromAudio(audio, nowMs);

    const DetectionResult previous = g_detectionResult;
    g_detectionResult = g_detection.evaluate(g_snapshot);
    handleDetectionResult(previous, nowMs);
  }

  advanceDispatchWorkflow(nowMs);
  g_alerts.update(g_detectionResult.state, g_alertAcknowledged, nowMs);
  g_web.handleClient();
}

#include "core/api_formatter.h"

#include <ArduinoJson.h>

namespace ares {

namespace {

template <typename TObject>
void writeDispatchObject(TObject dispatchObject, const DispatchStatus& dispatch) {
  dispatchObject["active"] = dispatch.active;
  dispatchObject["mode"] = dispatch.mode;
  dispatchObject["incidentLabel"] = dispatch.incidentLabel;
  dispatchObject["targetZone"] = dispatch.targetZone;
  dispatchObject["teamStatus"] = dispatch.teamStatus;
  dispatchObject["droneStatus"] = dispatch.droneStatus;
  dispatchObject["lastUpdatedAtMs"] = dispatch.lastUpdatedAtMs;
}

template <typename TDocument>
void writeConfigObject(TDocument& doc, const RuntimeConfig& config) {
  doc["nodeId"] = config.network.nodeId;
  doc["ssid"] = config.network.ssid;
  doc["wifiChannel"] = config.network.wifiChannel;
  doc["maxClients"] = config.network.maxClients;

  JsonObject sensors = doc["sensors"].template to<JsonObject>();
  sensors["thermalSampleIntervalMs"] = config.sensors.thermalSampleIntervalMs;
  sensors["audioSampleIntervalMs"] = config.sensors.audioSampleIntervalMs;
  sensors["audioWindowMs"] = config.sensors.audioWindowMs;
  sensors["audioPeakDebounceMs"] = config.sensors.audioPeakDebounceMs;
  sensors["audioDigitalActiveLow"] = config.sensors.audioDigitalActiveLow;
  sensors["useDummyThermalData"] = config.sensors.useDummyThermalData;
  sensors["useDummyAudioData"] = config.sensors.useDummyAudioData;

  JsonObject detection = doc["detection"].template to<JsonObject>();
  detection["tempWatchC"] = config.detection.tempWatchC;
  detection["tempAlertC"] = config.detection.tempAlertC;
  detection["thermalWeakSamples"] = config.detection.thermalWeakSamples;
  detection["thermalStrongSamples"] = config.detection.thermalStrongSamples;
  detection["audioClusterPeaks"] = config.detection.audioClusterPeaks;
  detection["sustainedAnomalyMs"] = config.detection.sustainedAnomalyMs;
  detection["stateChangeConfirmCycles"] = config.detection.stateChangeConfirmCycles;
  detection["deEscalationCooldownMs"] = config.detection.deEscalationCooldownMs;
}

template <typename TObject>
void writeStatusObject(
    TObject statusObject,
    const DeviceStatus& status,
    const DetectionResult& detection) {
  statusObject["nodeId"] = status.nodeId;
  statusObject["ssid"] = status.ssid;
  statusObject["ip"] = status.ip;
  statusObject["uptimeMs"] = status.uptimeMs;
  statusObject["clientCount"] = status.clientCount;
  statusObject["state"] = toString(status.state);
  statusObject["confidenceScore"] = status.confidenceScore;
  statusObject["acked"] = status.acked;
  statusObject["lastAnomalyAtMs"] = status.lastAnomalyAtMs;

  JsonArray faults = statusObject["faults"].template to<JsonArray>();
  for (const auto& fault : status.faults) {
    faults.add(fault);
  }

  JsonObject evidence = statusObject["evidence"].template to<JsonObject>();
  evidence["thermalWeak"] = detection.thermalWeakEvidence;
  evidence["thermalStrong"] = detection.thermalStrongEvidence;
  evidence["audioCluster"] = detection.audioClusterEvidence;
  evidence["sustained"] = detection.sustainedEvidence;
  evidence["combined"] = detection.combinedEvidence;

  JsonObject dispatch = statusObject["dispatch"].template to<JsonObject>();
  writeDispatchObject(dispatch, status.dispatch);
}

template <typename TObject>
void writeSensorsObject(TObject sensorsObject, const SensorSnapshot& snapshot) {
  sensorsObject["thermalValid"] = snapshot.thermalValid;
  sensorsObject["audioCalibrated"] = snapshot.audioCalibrated;
  sensorsObject["audioDetected"] = snapshot.audioDetected;
  sensorsObject["ambientC"] = snapshot.ambientC;
  sensorsObject["objectC"] = snapshot.objectC;
  sensorsObject["tempDeltaC"] = snapshot.tempDeltaC;
  sensorsObject["audioRaw"] = snapshot.audioRaw;
  sensorsObject["audioBaseline"] = snapshot.audioBaseline;
  sensorsObject["audioSigma"] = snapshot.audioSigma;
  sensorsObject["audioThreshold"] = snapshot.audioThreshold;
  sensorsObject["audioPeakCount"] = snapshot.audioPeakCount;
  sensorsObject["sampledAtMs"] = snapshot.sampledAtMs;
}

template <typename TObject>
void writeEventsArray(TObject parentObject, const std::vector<EventRecord>& events) {
  JsonArray items = parentObject["events"].template to<JsonArray>();

  for (const auto& event : events) {
    JsonObject item = items.add<JsonObject>();
    item["id"] = event.id;
    item["timestampMs"] = event.timestampMs;
    item["type"] = toString(event.type);
    item["state"] = toString(event.state);
    item["confidenceScore"] = event.confidenceScore;
    item["acknowledged"] = event.acknowledged;
    item["message"] = event.message;
  }
}

}  // namespace

std::string buildStatusJson(const DeviceStatus& status, const DetectionResult& detection) {
  JsonDocument doc;
  JsonObject root = doc.to<JsonObject>();
  writeStatusObject(root, status, detection);

  std::string json;
  serializeJson(doc, json);
  return json;
}

std::string buildSensorsJson(const SensorSnapshot& snapshot) {
  JsonDocument doc;
  JsonObject root = doc.to<JsonObject>();
  writeSensorsObject(root, snapshot);

  std::string json;
  serializeJson(doc, json);
  return json;
}

std::string buildEventsJson(const std::vector<EventRecord>& events) {
  JsonDocument doc;
  JsonObject root = doc.to<JsonObject>();
  writeEventsArray(root, events);

  std::string json;
  serializeJson(doc, json);
  return json;
}

std::string buildConfigJson(const RuntimeConfig& config) {
  JsonDocument doc;
  JsonObject root = doc.to<JsonObject>();
  writeConfigObject(root, config);

  std::string json;
  serializeJson(doc, json);
  return json;
}

std::string buildDashboardJson(
    const DeviceStatus& status,
    const DetectionResult& detection,
    const SensorSnapshot& snapshot,
    const RuntimeConfig& config,
    const std::vector<EventRecord>& events) {
  JsonDocument doc;
  JsonObject root = doc.to<JsonObject>();

  JsonObject statusObject = root["status"].to<JsonObject>();
  writeStatusObject(statusObject, status, detection);

  JsonObject sensorsObject = root["sensors"].to<JsonObject>();
  writeSensorsObject(sensorsObject, snapshot);

  JsonObject configObject = root["config"].to<JsonObject>();
  writeConfigObject(configObject, config);

  writeEventsArray(root, events);

  std::string json;
  serializeJson(doc, json);
  return json;
}

bool mergeConfigPatch(const std::string& jsonBody, RuntimeConfig& config, std::string& error) {
  JsonDocument patch;
  const DeserializationError result = deserializeJson(patch, jsonBody);
  if (result) {
    error = result.c_str();
    return false;
  }

  if (patch["sensors"]["thermalSampleIntervalMs"].is<uint32_t>()) {
    config.sensors.thermalSampleIntervalMs = patch["sensors"]["thermalSampleIntervalMs"];
  }

  if (patch["sensors"]["audioSampleIntervalMs"].is<uint32_t>()) {
    config.sensors.audioSampleIntervalMs = patch["sensors"]["audioSampleIntervalMs"];
  }

  if (patch["sensors"]["audioWindowMs"].is<uint32_t>()) {
    config.sensors.audioWindowMs = patch["sensors"]["audioWindowMs"];
  }

  if (patch["sensors"]["audioPeakDebounceMs"].is<uint32_t>()) {
    config.sensors.audioPeakDebounceMs = patch["sensors"]["audioPeakDebounceMs"];
  }

  if (patch["sensors"]["audioDigitalActiveLow"].is<bool>()) {
    config.sensors.audioDigitalActiveLow = patch["sensors"]["audioDigitalActiveLow"];
  }

  if (patch["sensors"]["useDummyThermalData"].is<bool>()) {
    config.sensors.useDummyThermalData = patch["sensors"]["useDummyThermalData"];
  }

  if (patch["sensors"]["useDummyAudioData"].is<bool>()) {
    config.sensors.useDummyAudioData = patch["sensors"]["useDummyAudioData"];
  }

  if (patch["detection"]["tempWatchC"].is<float>()) {
    config.detection.tempWatchC = patch["detection"]["tempWatchC"];
  }

  if (patch["detection"]["tempAlertC"].is<float>()) {
    config.detection.tempAlertC = patch["detection"]["tempAlertC"];
  }

  if (patch["detection"]["thermalWeakSamples"].is<uint8_t>()) {
    config.detection.thermalWeakSamples = patch["detection"]["thermalWeakSamples"];
  }

  if (patch["detection"]["thermalStrongSamples"].is<uint8_t>()) {
    config.detection.thermalStrongSamples = patch["detection"]["thermalStrongSamples"];
  }

  if (patch["detection"]["audioClusterPeaks"].is<uint8_t>()) {
    config.detection.audioClusterPeaks = patch["detection"]["audioClusterPeaks"];
  }

  if (patch["detection"]["sustainedAnomalyMs"].is<uint32_t>()) {
    config.detection.sustainedAnomalyMs = patch["detection"]["sustainedAnomalyMs"];
  }

  if (patch["detection"]["stateChangeConfirmCycles"].is<uint8_t>()) {
    config.detection.stateChangeConfirmCycles = patch["detection"]["stateChangeConfirmCycles"];
  }

  if (patch["detection"]["deEscalationCooldownMs"].is<uint32_t>()) {
    config.detection.deEscalationCooldownMs =
        patch["detection"]["deEscalationCooldownMs"];
  }

  if (config.detection.tempAlertC < config.detection.tempWatchC) {
    error = "tempAlertC must be greater than or equal to tempWatchC";
    return false;
  }

  if (config.sensors.audioSampleIntervalMs == 0 ||
      config.sensors.thermalSampleIntervalMs == 0) {
    error = "Sampling intervals must be greater than zero";
    return false;
  }

  if (config.detection.audioClusterPeaks == 0) {
    error = "audioClusterPeaks must be greater than zero";
    return false;
  }

  return true;
}

}  // namespace ares

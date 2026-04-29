#include <string>

#include <unity.h>

#include "config.h"
#include "core/api_formatter.h"
#include "core/detection_engine.h"
#include "core/event_log.h"

using namespace ares;

namespace {

SensorSnapshot makeSnapshot(
    const uint32_t nowMs,
    const float objectC,
    const uint8_t audioPeaks,
    const bool thermalValid = true,
    const bool audioCalibrated = true) {
  SensorSnapshot snapshot;
  snapshot.thermalValid = thermalValid;
  snapshot.audioCalibrated = audioCalibrated;
  snapshot.audioDetected = audioPeaks > 0;
  snapshot.ambientC = 23.0F;
  snapshot.objectC = objectC;
  snapshot.tempDeltaC = objectC - snapshot.ambientC;
  snapshot.audioPeakCount = audioPeaks;
  snapshot.sampledAtMs = nowMs;
  return snapshot;
}

void test_thermal_only_reaches_watch_without_alert() {
  DetectionEngine engine(makeDefaultConfig().detection);

  const DetectionResult first = engine.evaluate(makeSnapshot(1000, 29.2F, 0));
  TEST_ASSERT_TRUE(first.thermalWeakEvidence);
  TEST_ASSERT_EQUAL(static_cast<int>(SystemState::Normal), static_cast<int>(first.state));

  const DetectionResult second = engine.evaluate(makeSnapshot(2000, 29.3F, 0));
  TEST_ASSERT_TRUE(second.thermalWeakEvidence);
  TEST_ASSERT_EQUAL(30, second.confidenceScore);
  TEST_ASSERT_EQUAL(static_cast<int>(SystemState::Watch), static_cast<int>(second.state));
}

void test_audio_only_reaches_alert_after_confirmation() {
  DetectionEngine engine(makeDefaultConfig().detection);

  const DetectionResult first = engine.evaluate(makeSnapshot(1000, 24.0F, 1, false, true));
  TEST_ASSERT_TRUE(first.audioClusterEvidence);
  TEST_ASSERT_EQUAL(70, first.confidenceScore);
  TEST_ASSERT_EQUAL(static_cast<int>(SystemState::Normal), static_cast<int>(first.state));

  const DetectionResult confirmed = engine.evaluate(makeSnapshot(1100, 24.0F, 1, false, true));
  TEST_ASSERT_EQUAL(static_cast<int>(SystemState::Alert),
                    static_cast<int>(confirmed.state));
}

void test_combined_evidence_reaches_alert_after_confirmation() {
  DetectionEngine engine(makeDefaultConfig().detection);

  const DetectionResult first = engine.evaluate(makeSnapshot(1000, 35.4F, 1));
  TEST_ASSERT_EQUAL(155, first.confidenceScore);
  TEST_ASSERT_EQUAL(static_cast<int>(SystemState::Normal), static_cast<int>(first.state));

  const DetectionResult second = engine.evaluate(makeSnapshot(2000, 35.6F, 1));
  TEST_ASSERT_TRUE(second.thermalStrongEvidence);
  TEST_ASSERT_TRUE(second.audioClusterEvidence);
  TEST_ASSERT_TRUE(second.combinedEvidence);
  TEST_ASSERT_EQUAL(155, second.confidenceScore);
  TEST_ASSERT_EQUAL(static_cast<int>(SystemState::Alert),
                    static_cast<int>(second.state));

  const DetectionResult confirmed = engine.evaluate(makeSnapshot(3000, 35.8F, 1));
  TEST_ASSERT_EQUAL(static_cast<int>(SystemState::Alert),
                    static_cast<int>(confirmed.state));
}

void test_noise_does_not_trigger_watch() {
  DetectionEngine engine(makeDefaultConfig().detection);

  for (uint32_t now = 1000; now <= 6000; now += 1000) {
    const DetectionResult result = engine.evaluate(makeSnapshot(now, 24.0F, 0));
    TEST_ASSERT_EQUAL(0, result.confidenceScore);
    TEST_ASSERT_EQUAL(static_cast<int>(SystemState::Normal), static_cast<int>(result.state));
  }
}

void test_alert_cooldown_blocks_immediate_recovery() {
  DetectionEngine engine(makeDefaultConfig().detection);

  engine.evaluate(makeSnapshot(1000, 35.3F, 1));
  engine.evaluate(makeSnapshot(2000, 35.4F, 1));
  engine.evaluate(makeSnapshot(3000, 35.5F, 1));
  TEST_ASSERT_EQUAL(static_cast<int>(SystemState::Alert),
                    static_cast<int>(engine.evaluate(makeSnapshot(4000, 35.6F, 1)).state));

  TEST_ASSERT_EQUAL(static_cast<int>(SystemState::Alert),
                    static_cast<int>(engine.evaluate(makeSnapshot(9000, 24.0F, 0)).state));
  TEST_ASSERT_EQUAL(static_cast<int>(SystemState::Alert),
                    static_cast<int>(engine.evaluate(makeSnapshot(14000, 24.0F, 0)).state));
  TEST_ASSERT_EQUAL(static_cast<int>(SystemState::Normal),
                    static_cast<int>(engine.evaluate(makeSnapshot(15000, 24.0F, 0)).state));
  TEST_ASSERT_EQUAL(static_cast<int>(SystemState::Normal),
                    static_cast<int>(engine.evaluate(makeSnapshot(16000, 24.0F, 0)).state));
}

void test_event_log_keeps_latest_fifty_entries() {
  EventLog log;
  for (int index = 0; index < 55; ++index) {
    log.append(EventType::ManualCheck, SystemState::Watch, index, "event", false, index);
  }

  const auto events = log.recent(50);
  TEST_ASSERT_EQUAL_UINT32(50, log.size());
  TEST_ASSERT_EQUAL_UINT32(55, events.front().id);
  TEST_ASSERT_EQUAL_UINT32(6, events.back().id);
}

void test_config_patch_and_status_json() {
  RuntimeConfig config = makeDefaultConfig();
  std::string error;
  const bool merged = mergeConfigPatch(
      R"({"sensors":{"useDummyThermalData":false,"useDummyAudioData":false},"detection":{"tempWatchC":34.2,"tempAlertC":35.1,"audioClusterPeaks":2}})",
      config,
      error);

  TEST_ASSERT_TRUE(merged);
  TEST_ASSERT_FALSE(config.sensors.useDummyThermalData);
  TEST_ASSERT_FALSE(config.sensors.useDummyAudioData);
  TEST_ASSERT_EQUAL_UINT8(2, config.detection.audioClusterPeaks);
  TEST_ASSERT_EQUAL_FLOAT(34.2F, config.detection.tempWatchC);
  TEST_ASSERT_EQUAL_FLOAT(35.1F, config.detection.tempAlertC);

  DeviceStatus status;
  status.nodeId = "ares-node-01";
  status.ssid = "ARES_NET";
  status.ip = "192.168.4.1";
  status.uptimeMs = 1234;
  status.clientCount = 2;
  status.state = SystemState::Watch;
  status.confidenceScore = 45;
  status.acked = false;
  status.lastAnomalyAtMs = 1200;
  status.faults = {"audio_calibrating"};
  status.dispatch.active = true;
  status.dispatch.incidentLabel = "Alert-level anomaly requires responder review";
  status.dispatch.targetZone = "Node ares-node-01";
  status.dispatch.teamStatus = "requested";
  status.dispatch.droneStatus = "pending";

  DetectionResult result;
  result.state = SystemState::Watch;
  result.confidenceScore = 45;
  result.audioClusterEvidence = true;

  const std::string json = buildStatusJson(status, result);
  TEST_ASSERT_NOT_EQUAL(std::string::npos, json.find("\"nodeId\":\"ares-node-01\""));
  TEST_ASSERT_NOT_EQUAL(std::string::npos, json.find("\"state\":\"watch\""));
  TEST_ASSERT_NOT_EQUAL(std::string::npos, json.find("\"audio_calibrating\""));
  TEST_ASSERT_NOT_EQUAL(std::string::npos, json.find("\"dispatch\""));
  TEST_ASSERT_NOT_EQUAL(std::string::npos, json.find("\"teamStatus\":\"requested\""));

  SensorSnapshot snapshot;
  snapshot.thermalValid = true;
  snapshot.audioCalibrated = true;
  snapshot.audioDetected = true;
  snapshot.ambientC = 24.0F;
  snapshot.objectC = 29.0F;
  snapshot.tempDeltaC = 5.0F;
  snapshot.audioRaw = 0;
  snapshot.audioThreshold = 0;
  snapshot.audioPeakCount = 1;
  snapshot.sampledAtMs = 1234;

  EventLog log;
  log.append(EventType::DispatchUpdate, SystemState::Watch, 45,
             "Rescue team requested from dashboard.", false, 1234);

  const std::string dashboardJson =
      buildDashboardJson(status, result, snapshot, config, log.recent(5));
  TEST_ASSERT_NOT_EQUAL(std::string::npos, dashboardJson.find("\"status\""));
  TEST_ASSERT_NOT_EQUAL(std::string::npos, dashboardJson.find("\"sensors\""));
  TEST_ASSERT_NOT_EQUAL(std::string::npos, dashboardJson.find("\"config\""));
  TEST_ASSERT_NOT_EQUAL(std::string::npos,
                        dashboardJson.find("\"useDummyThermalData\":false"));
  TEST_ASSERT_NOT_EQUAL(std::string::npos,
                        dashboardJson.find("\"useDummyAudioData\":false"));
  TEST_ASSERT_NOT_EQUAL(std::string::npos,
                        dashboardJson.find("\"incidentLabel\":\"Alert-level anomaly requires responder review\""));
  TEST_ASSERT_NOT_EQUAL(std::string::npos,
                        dashboardJson.find("\"type\":\"dispatch_update\""));
}

}  // namespace

void setUp() {}

void tearDown() {}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_thermal_only_reaches_watch_without_alert);
  RUN_TEST(test_audio_only_reaches_alert_after_confirmation);
  RUN_TEST(test_combined_evidence_reaches_alert_after_confirmation);
  RUN_TEST(test_noise_does_not_trigger_watch);
  RUN_TEST(test_alert_cooldown_blocks_immediate_recovery);
  RUN_TEST(test_event_log_keeps_latest_fifty_entries);
  RUN_TEST(test_config_patch_and_status_json);
  return UNITY_END();
}

#pragma once

#include <string>
#include <vector>

#include "config.h"
#include "core/ares_types.h"

namespace ares {

std::string buildStatusJson(const DeviceStatus& status, const DetectionResult& detection);
std::string buildSensorsJson(const SensorSnapshot& snapshot);
std::string buildEventsJson(const std::vector<EventRecord>& events);
std::string buildConfigJson(const RuntimeConfig& config);
std::string buildDashboardJson(
    const DeviceStatus& status,
    const DetectionResult& detection,
    const SensorSnapshot& snapshot,
    const RuntimeConfig& config,
    const std::vector<EventRecord>& events);
bool mergeConfigPatch(const std::string& jsonBody, RuntimeConfig& config, std::string& error);

}  // namespace ares

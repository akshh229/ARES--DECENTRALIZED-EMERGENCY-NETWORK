#pragma once

#include <cstddef>
#include <functional>
#include <string>
#include <vector>

#include <WebServer.h>

#include "config.h"
#include "core/ares_types.h"

namespace ares {

struct WebCallbacks {
  std::function<DeviceStatus()> statusProvider;
  std::function<DetectionResult()> detectionProvider;
  std::function<SensorSnapshot()> sensorProvider;
  std::function<std::vector<EventRecord>(std::size_t)> eventsProvider;
  std::function<RuntimeConfig()> configProvider;
  std::function<bool(const RuntimeConfig&, std::string&)> onConfigUpdated;
  std::function<void()> onAcknowledge;
  std::function<void(const std::string&)> onManualCheck;
  std::function<bool(std::string&)> onDispatchTeam;
  std::function<bool(std::string&)> onDispatchDrone;
};

class AresWebServer {
 public:
  AresWebServer();

  void begin(WebCallbacks callbacks);
  void handleClient();

 private:
  void registerRoutes();
  void serveFile(const char* path, const char* contentType);
  void handleStatus();
  void handleDashboard();
  void handleSensors();
  void handleEvents();
  void handleConfigGet();
  void handleConfigPost();
  void handleAck();
  void handleCheck();
  void handleDispatchTeam();
  void handleDispatchDrone();

  WebServer server_;
  WebCallbacks callbacks_ {};
};

}  // namespace ares

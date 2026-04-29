#include "device/web_server.h"

#include <LittleFS.h>
#include <ArduinoJson.h>

#include <algorithm>
#include <utility>

#include "config.h"
#include "core/api_formatter.h"

namespace ares {

namespace {

std::size_t clampLimit(const int requestedLimit) {
  if (requestedLimit <= 0) {
    return 1U;
  }

  const std::size_t limit = static_cast<std::size_t>(requestedLimit);
  return limit > kEventLogCapacity ? kEventLogCapacity : limit;
}

void applyNoCacheHeaders(WebServer& server) {
  server.sendHeader("Cache-Control", "no-store, no-cache, must-revalidate, max-age=0");
  server.sendHeader("Pragma", "no-cache");
  server.sendHeader("Expires", "0");
}

}  // namespace

AresWebServer::AresWebServer() : server_(80) {}

void AresWebServer::begin(WebCallbacks callbacks) {
  callbacks_ = std::move(callbacks);
  registerRoutes();
  server_.begin();
}

void AresWebServer::handleClient() {
  server_.handleClient();
}

void AresWebServer::registerRoutes() {
  server_.on("/", HTTP_GET, [this]() { serveFile("/index.html", "text/html"); });
  server_.on("/style.css", HTTP_GET, [this]() { serveFile("/style.css", "text/css"); });
  server_.on("/app.js", HTTP_GET, [this]() { serveFile("/app.js", "application/javascript"); });
  server_.on("/api/status", HTTP_GET, [this]() { handleStatus(); });
  server_.on("/api/dashboard", HTTP_GET, [this]() { handleDashboard(); });
  server_.on("/api/sensors", HTTP_GET, [this]() { handleSensors(); });
  server_.on("/api/events", HTTP_GET, [this]() { handleEvents(); });
  server_.on("/api/config", HTTP_GET, [this]() { handleConfigGet(); });
  server_.on("/api/config", HTTP_POST, [this]() { handleConfigPost(); });
  server_.on("/api/ack", HTTP_POST, [this]() { handleAck(); });
  server_.on("/api/check", HTTP_POST, [this]() { handleCheck(); });
  server_.on("/api/dispatch/team", HTTP_POST, [this]() { handleDispatchTeam(); });
  server_.on("/api/dispatch/drone", HTTP_POST, [this]() { handleDispatchDrone(); });
  server_.onNotFound([this]() {
    server_.send(404, "application/json",
                 "{\"error\":\"Route not found on ARES-Net node.\"}");
  });
}

void AresWebServer::serveFile(const char* path, const char* contentType) {
  fs::File file = LittleFS.open(path, "r");
  if (!file) {
    server_.send(503, "text/plain", "Dashboard asset unavailable.");
    return;
  }

  applyNoCacheHeaders(server_);
  server_.streamFile(file, contentType);
  file.close();
}

void AresWebServer::handleStatus() {
  const std::string payload =
      buildStatusJson(callbacks_.statusProvider(), callbacks_.detectionProvider());
  applyNoCacheHeaders(server_);
  server_.send(200, "application/json", payload.c_str());
}

void AresWebServer::handleDashboard() {
  const std::string payload = buildDashboardJson(
      callbacks_.statusProvider(),
      callbacks_.detectionProvider(),
      callbacks_.sensorProvider(),
      callbacks_.configProvider(),
      callbacks_.eventsProvider(kEventLogCapacity));
  applyNoCacheHeaders(server_);
  server_.send(200, "application/json", payload.c_str());
}

void AresWebServer::handleSensors() {
  const std::string payload = buildSensorsJson(callbacks_.sensorProvider());
  applyNoCacheHeaders(server_);
  server_.send(200, "application/json", payload.c_str());
}

void AresWebServer::handleEvents() {
  std::size_t limit = kEventLogCapacity;
  if (server_.hasArg("limit")) {
    limit = clampLimit(server_.arg("limit").toInt());
  }

  const std::string payload = buildEventsJson(callbacks_.eventsProvider(limit));
  applyNoCacheHeaders(server_);
  server_.send(200, "application/json", payload.c_str());
}

void AresWebServer::handleConfigGet() {
  const std::string payload = buildConfigJson(callbacks_.configProvider());
  applyNoCacheHeaders(server_);
  server_.send(200, "application/json", payload.c_str());
}

void AresWebServer::handleConfigPost() {
  RuntimeConfig updated = callbacks_.configProvider();
  std::string error;
  if (!mergeConfigPatch(server_.arg("plain").c_str(), updated, error)) {
    applyNoCacheHeaders(server_);
    server_.send(400, "application/json",
                 (std::string("{\"error\":\"") + error + "\"}").c_str());
    return;
  }

  if (!callbacks_.onConfigUpdated(updated, error)) {
    applyNoCacheHeaders(server_);
    server_.send(500, "application/json",
                 (std::string("{\"error\":\"") + error + "\"}").c_str());
    return;
  }

  const std::string payload = buildConfigJson(updated);
  applyNoCacheHeaders(server_);
  server_.send(200, "application/json", payload.c_str());
}

void AresWebServer::handleAck() {
  callbacks_.onAcknowledge();
  applyNoCacheHeaders(server_);
  server_.send(200, "application/json", "{\"ok\":true}");
}

void AresWebServer::handleCheck() {
  std::string note;
  if (server_.hasArg("plain") && server_.arg("plain").length() > 0) {
    JsonDocument body;
    const DeserializationError error = deserializeJson(body, server_.arg("plain"));
    if (error) {
      applyNoCacheHeaders(server_);
      server_.send(400, "application/json",
                   "{\"error\":\"Invalid JSON body for manual check.\"}");
      return;
    }

    if (body["note"].is<const char*>()) {
      note = body["note"].as<const char*>();
    }
  }

  callbacks_.onManualCheck(note);
  applyNoCacheHeaders(server_);
  server_.send(200, "application/json", "{\"ok\":true}");
}

void AresWebServer::handleDispatchTeam() {
  std::string error;
  if (!callbacks_.onDispatchTeam(error)) {
    const std::string payload = std::string("{\"error\":\"") + error + "\"}";
    applyNoCacheHeaders(server_);
    server_.send(409, "application/json", payload.c_str());
    return;
  }

  applyNoCacheHeaders(server_);
  server_.send(200, "application/json", "{\"ok\":true}");
}

void AresWebServer::handleDispatchDrone() {
  std::string error;
  if (!callbacks_.onDispatchDrone(error)) {
    const std::string payload = std::string("{\"error\":\"") + error + "\"}";
    applyNoCacheHeaders(server_);
    server_.send(409, "application/json", payload.c_str());
    return;
  }

  applyNoCacheHeaders(server_);
  server_.send(200, "application/json", "{\"ok\":true}");
}

}  // namespace ares

#include "device/alert_manager.h"

#include <Arduino.h>

namespace ares {

AlertManager::AlertManager(const int ledPin, const int buzzerPin)
    : ledPin_(ledPin), buzzerPin_(buzzerPin) {}

void AlertManager::begin() {
  if (ledPin_ >= 0) {
    pinMode(ledPin_, OUTPUT);
    digitalWrite(ledPin_, LOW);
  }

  if (buzzerPin_ >= 0) {
    pinMode(buzzerPin_, OUTPUT);
    digitalWrite(buzzerPin_, LOW);
  }
}

void AlertManager::update(const SystemState state, const bool acknowledged, const uint32_t nowMs) {
  const bool slowBlink = (nowMs / 600U) % 2U == 0U;
  const bool fastBlink = (nowMs / 180U) % 2U == 0U;

  bool ledOn = false;
  bool buzzerOn = false;

  if (state == SystemState::Watch) {
    ledOn = slowBlink;
  }

  if (state == SystemState::Alert) {
    ledOn = acknowledged ? true : fastBlink;
    buzzerOn = !acknowledged && fastBlink;
  }

  if (ledPin_ >= 0) {
    digitalWrite(ledPin_, ledOn ? HIGH : LOW);
  }

  if (buzzerPin_ >= 0) {
    digitalWrite(buzzerPin_, buzzerOn ? HIGH : LOW);
  }
}

}  // namespace ares

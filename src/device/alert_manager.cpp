#include "device/alert_manager.h"

#include <Arduino.h>

namespace ares {

AlertManager::AlertManager(
    const int yellowLedPin,
    const int redLedPin,
    const int buzzerPin,
    const bool redLedInstalled)
    : yellowLedPin_(yellowLedPin),
      redLedPin_(redLedPin),
      buzzerPin_(buzzerPin),
      redLedInstalled_(redLedInstalled) {}

void AlertManager::begin() {
  if (yellowLedPin_ >= 0) {
    pinMode(yellowLedPin_, OUTPUT);
    digitalWrite(yellowLedPin_, LOW);
  }

  if (redLedPin_ >= 0) {
    pinMode(redLedPin_, OUTPUT);
    digitalWrite(redLedPin_, LOW);
  }

  if (buzzerPin_ >= 0) {
    pinMode(buzzerPin_, OUTPUT);
    digitalWrite(buzzerPin_, LOW);
  }
}

void AlertManager::update(const SystemState state, const bool acknowledged, const uint32_t nowMs) {
  const bool slowBlink = (nowMs / 600U) % 2U == 0U;
  const bool fastBlink = (nowMs / 180U) % 2U == 0U;

  bool yellowOn = false;
  bool redOn = false;
  bool buzzerOn = false;

  switch (state) {
    case SystemState::Normal:
      yellowOn = true;
      break;
    case SystemState::Watch:
      yellowOn = slowBlink;
      break;
    case SystemState::Alert:
      if (redLedInstalled_ && redLedPin_ >= 0) {
        redOn = acknowledged ? true : fastBlink;
      } else {
        yellowOn = acknowledged ? true : fastBlink;
      }
      buzzerOn = !acknowledged && fastBlink;
      break;
  }

  if (yellowLedPin_ >= 0) {
    digitalWrite(yellowLedPin_, yellowOn ? HIGH : LOW);
  }

  if (redLedPin_ >= 0) {
    digitalWrite(redLedPin_, redOn ? HIGH : LOW);
  }

  if (buzzerPin_ >= 0) {
    digitalWrite(buzzerPin_, buzzerOn ? HIGH : LOW);
  }
}

}  // namespace ares

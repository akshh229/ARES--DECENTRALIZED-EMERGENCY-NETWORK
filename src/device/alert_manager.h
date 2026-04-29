#pragma once

#include "core/ares_types.h"

namespace ares {

class AlertManager {
 public:
  AlertManager(int yellowLedPin, int redLedPin, int buzzerPin, bool redLedInstalled);

  void begin();
  void update(SystemState state, bool acknowledged, uint32_t nowMs);

 private:
  int yellowLedPin_ = -1;
  int redLedPin_ = -1;
  int buzzerPin_ = -1;
  bool redLedInstalled_ = false;
};

}  // namespace ares

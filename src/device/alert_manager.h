#pragma once

#include "core/ares_types.h"

namespace ares {

class AlertManager {
 public:
  AlertManager(int ledPin, int buzzerPin);

  void begin();
  void update(SystemState state, bool acknowledged, uint32_t nowMs);

 private:
  int ledPin_ = -1;
  int buzzerPin_ = -1;
};

}  // namespace ares

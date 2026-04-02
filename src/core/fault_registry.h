#pragma once

#include <array>
#include <vector>

#include "core/ares_types.h"

namespace ares {

class FaultRegistry {
 public:
  bool set(FaultCode code, bool active);
  bool isActive(FaultCode code) const;
  std::vector<std::string> activeFaults() const;

 private:
  std::array<bool, kFaultCodeCount> active_ {};
};

}  // namespace ares

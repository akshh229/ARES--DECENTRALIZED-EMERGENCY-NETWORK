#include "core/fault_registry.h"

#include <cstddef>

namespace ares {

namespace {

std::size_t indexFor(const FaultCode code) {
  return static_cast<std::size_t>(code);
}

}  // namespace

bool FaultRegistry::set(const FaultCode code, const bool active) {
  const std::size_t index = indexFor(code);
  if (active_[index] == active) {
    return false;
  }

  active_[index] = active;
  return true;
}

bool FaultRegistry::isActive(const FaultCode code) const {
  return active_[indexFor(code)];
}

std::vector<std::string> FaultRegistry::activeFaults() const {
  std::vector<std::string> faults;
  faults.reserve(kFaultCodeCount);

  for (std::size_t index = 0; index < active_.size(); ++index) {
    if (!active_[index]) {
      continue;
    }

    faults.emplace_back(toString(static_cast<FaultCode>(index)));
  }

  return faults;
}

}  // namespace ares

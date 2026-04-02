#pragma once

#include <array>
#include <cstddef>
#include <vector>

#include "config.h"
#include "core/ares_types.h"

namespace ares {

class EventLog {
 public:
  void append(
      EventType type,
      SystemState state,
      int confidenceScore,
      const std::string& message,
      bool acknowledged,
      uint32_t timestampMs);

  std::vector<EventRecord> recent(std::size_t limit) const;
  std::size_t size() const;

 private:
  std::array<EventRecord, kEventLogCapacity> buffer_ {};
  std::size_t count_ = 0;
  std::size_t nextWriteIndex_ = 0;
  uint32_t nextId_ = 1;
};

}  // namespace ares

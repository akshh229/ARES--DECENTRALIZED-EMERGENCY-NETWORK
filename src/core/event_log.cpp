#include "core/event_log.h"

#include <algorithm>

namespace ares {

void EventLog::append(
    const EventType type,
    const SystemState state,
    const int confidenceScore,
    const std::string& message,
    const bool acknowledged,
    const uint32_t timestampMs) {
  EventRecord record;
  record.id = nextId_++;
  record.timestampMs = timestampMs;
  record.type = type;
  record.state = state;
  record.confidenceScore = confidenceScore;
  record.acknowledged = acknowledged;
  record.message = message;

  buffer_[nextWriteIndex_] = record;

  nextWriteIndex_ = (nextWriteIndex_ + 1) % buffer_.size();
  count_ = std::min<std::size_t>(count_ + 1, buffer_.size());
}

std::vector<EventRecord> EventLog::recent(const std::size_t limit) const {
  const std::size_t boundedLimit = std::min(limit, count_);
  std::vector<EventRecord> events;
  events.reserve(boundedLimit);

  for (std::size_t offset = 0; offset < boundedLimit; ++offset) {
    const std::size_t index =
        (nextWriteIndex_ + buffer_.size() - 1 - offset) % buffer_.size();
    events.push_back(buffer_[index]);
  }

  return events;
}

std::size_t EventLog::size() const {
  return count_;
}

}  // namespace ares

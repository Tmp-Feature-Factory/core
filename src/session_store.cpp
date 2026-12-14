#include "helix/session_store.hpp"

#include <chrono>
#include <ctime>
#include <iomanip>
#include <sstream>

namespace helix {

namespace {

std::string nowIso8601() {
  using clock = std::chrono::system_clock;
  const auto now = clock::now();
  const std::time_t t = clock::to_time_t(now);
  std::tm tm{};
#if defined(_WIN32)
  gmtime_s(&tm, &t);
#else
  gmtime_r(&t, &tm);
#endif
  std::ostringstream oss;
  oss << std::put_time(&tm, "%Y-%m-%dT%H:%M:%SZ");
  return oss.str();
}

} // namespace

SessionRecord SessionStore::add(int focusSeconds, bool completed, const std::string& label) {
  SessionRecord record;
  record.id = "sess-" + std::to_string(nextId_++);
  record.startedAt = nowIso8601();
  record.focusSeconds = focusSeconds < 0 ? 0 : focusSeconds;
  record.completed = completed;
  record.label = label.empty() ? (completed ? "Focus complete" : "Focus interrupted") : label;
  sessions_.insert(sessions_.begin(), record);
  return record;
}

void SessionStore::clear() {
  sessions_.clear();
}

int SessionStore::totalFocusSeconds() const {
  int total = 0;
  for (const auto& s : sessions_) {
    total += s.focusSeconds;
  }
  return total;
}

} // namespace helix

#pragma once

#include "helix/types.hpp"

#include <filesystem>
#include <string>
#include <vector>

namespace helix {

class SessionStore {
public:
  const std::vector<SessionRecord>& all() const { return sessions_; }
  /** `startedAt` defaults to the current time. */
  SessionRecord add(int focusSeconds, bool completed, const std::string& label = "",
                    const std::string& startedAt = "");
  void clear();
  std::size_t size() const { return sessions_.size(); }
  int totalFocusSeconds() const;

  /** Load saved sessions. Returns false when the file must not be written during this run. */
  bool load(const std::filesystem::path& file);
  bool save(const std::filesystem::path& file) const;

  static std::string nowIso8601();

private:
  std::vector<SessionRecord> sessions_;
  int nextId_ = 1;
};

} // namespace helix

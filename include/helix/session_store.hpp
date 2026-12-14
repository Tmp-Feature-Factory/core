#pragma once

#include "helix/types.hpp"

#include <string>
#include <vector>

namespace helix {

class SessionStore {
public:
  const std::vector<SessionRecord>& all() const { return sessions_; }
  SessionRecord add(int focusSeconds, bool completed, const std::string& label = "");
  void clear();
  std::size_t size() const { return sessions_.size(); }
  int totalFocusSeconds() const;

private:
  std::vector<SessionRecord> sessions_;
  int nextId_ = 1;
};

} // namespace helix

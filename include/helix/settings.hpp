#pragma once

#include "helix/types.hpp"

#include <string>

namespace helix {

class SettingsStore {
public:
  Settings get() const { return settings_; }
  void set(Settings settings);
  bool setTheme(const std::string& theme);
  bool setFocusMinutes(int minutes);
  bool setBreakMinutes(int minutes);
  bool setLongBreakMinutes(int minutes);
  bool setSessionsUntilLongBreak(int count);
  void setSoundEnabled(bool enabled);

  static bool isValidTheme(const std::string& theme);

private:
  Settings settings_;
};

} // namespace helix

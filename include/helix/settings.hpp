#pragma once

#include "helix/types.hpp"

#include <filesystem>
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

  /** Load saved settings. Returns false when the file must not be written during this run. */
  bool load(const std::filesystem::path& file);
  bool save(const std::filesystem::path& file) const;

  static bool isValidTheme(const std::string& theme);

private:
  Settings settings_;
};

} // namespace helix

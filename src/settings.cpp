#include "helix/settings.hpp"

namespace helix {

void SettingsStore::set(Settings settings) {
  if (settings.focusMinutes < 1) settings.focusMinutes = 1;
  if (settings.focusMinutes > 120) settings.focusMinutes = 120;
  if (settings.breakMinutes < 1) settings.breakMinutes = 1;
  if (settings.breakMinutes > 60) settings.breakMinutes = 60;
  if (settings.longBreakMinutes < 1) settings.longBreakMinutes = 1;
  if (settings.longBreakMinutes > 60) settings.longBreakMinutes = 60;
  if (settings.sessionsUntilLongBreak < 1) settings.sessionsUntilLongBreak = 1;
  if (settings.sessionsUntilLongBreak > 12) settings.sessionsUntilLongBreak = 12;
  if (!isValidTheme(settings.theme)) settings.theme = "ember";
  settings_ = std::move(settings);
}

bool SettingsStore::setTheme(const std::string& theme) {
  if (!isValidTheme(theme)) {
    return false;
  }
  settings_.theme = theme;
  return true;
}

bool SettingsStore::setFocusMinutes(int minutes) {
  if (minutes < 1 || minutes > 120) {
    return false;
  }
  settings_.focusMinutes = minutes;
  return true;
}

bool SettingsStore::setBreakMinutes(int minutes) {
  if (minutes < 1 || minutes > 60) {
    return false;
  }
  settings_.breakMinutes = minutes;
  return true;
}

bool SettingsStore::setLongBreakMinutes(int minutes) {
  if (minutes < 1 || minutes > 60) {
    return false;
  }
  settings_.longBreakMinutes = minutes;
  return true;
}

bool SettingsStore::setSessionsUntilLongBreak(int count) {
  if (count < 1 || count > 12) {
    return false;
  }
  settings_.sessionsUntilLongBreak = count;
  return true;
}

void SettingsStore::setSoundEnabled(bool enabled) {
  settings_.soundEnabled = enabled;
}

bool SettingsStore::isValidTheme(const std::string& theme) {
  return theme == "ember" || theme == "frost" || theme == "moss";
}

} // namespace helix

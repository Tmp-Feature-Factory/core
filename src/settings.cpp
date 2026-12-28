#include "helix/settings.hpp"

#include "helix/data_files.hpp"

#include <set>
#include <sstream>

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

bool SettingsStore::load(const std::filesystem::path& file) {
  DataFile data = readDataFile(file, '=');
  Settings loaded;
  std::set<std::string> found;
  for (const auto& line : data.lines) {
    const auto equals = line.find('=');
    const std::string key = line.substr(0, equals);
    const std::string value = equals == std::string::npos ? "" : line.substr(equals + 1);
    bool ok = false;
    if (key == "focusMinutes") {
      ok = parseInt(value, loaded.focusMinutes);
    } else if (key == "breakMinutes") {
      ok = parseInt(value, loaded.breakMinutes);
    } else if (key == "soundEnabled") {
      ok = value == "true" || value == "false";
      if (ok) loaded.soundEnabled = value == "true";
    } else if (key == "theme") {
      ok = isValidTheme(value);
      if (ok) loaded.theme = value;
    }
    if (!ok || !found.insert(key).second) data.damaged = true;
  }
  if (!data.content.empty() && data.canSave && found.size() != 4) data.damaged = true;
  set(loaded); // clamps out-of-range values
  return finishLoading(file, data);
}

bool SettingsStore::save(const std::filesystem::path& file) const {
  std::ostringstream out;
  out << "version=1\n"
      << "focusMinutes=" << settings_.focusMinutes << "\n"
      << "breakMinutes=" << settings_.breakMinutes << "\n"
      << "soundEnabled=" << (settings_.soundEnabled ? "true" : "false") << "\n"
      << "theme=" << settings_.theme << "\n";
  return writeDataFile(file, out.str());
}

bool SettingsStore::isValidTheme(const std::string& theme) {
  return theme == "ember" || theme == "frost" || theme == "moss";
}

} // namespace helix

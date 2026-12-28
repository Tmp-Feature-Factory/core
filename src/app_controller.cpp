#include "helix/app_controller.hpp"

#include <cstdio>
#include <iostream>
#include <sstream>

namespace helix {

namespace {

std::string jsonEscape(const std::string& text) {
  std::string out;
  for (const char c : text) {
    if (c == '"' || c == '\\') {
      out += '\\';
      out += c;
    } else if (static_cast<unsigned char>(c) < 0x20) {
      char code[7];
      std::snprintf(code, sizeof(code), "\\u%04x", static_cast<unsigned>(c));
      out += code;
    } else {
      out += c;
    }
  }
  return out;
}

} // namespace

AppController::AppController() : AppController(std::filesystem::path()) {}

AppController::AppController(const std::filesystem::path& dataDir) {
  if (!dataDir.empty()) {
    const auto settingsFile = dataDir / "settings.txt";
    const auto sessionsFile = dataDir / "sessions.tsv";
    if (settings_.load(settingsFile)) settingsFile_ = settingsFile;
    if (sessions_.load(sessionsFile)) sessionsFile_ = sessionsFile;
  }
  syncTimerSettings();
}

void AppController::saveSettings() const {
  if (!settingsFile_.empty() && !settings_.save(settingsFile_)) {
    std::cerr << "helix: warning: failed to save " << settingsFile_.u8string() << "\n";
  }
}

void AppController::saveSessions() const {
  if (!sessionsFile_.empty() && !sessions_.save(sessionsFile_)) {
    std::cerr << "helix: warning: failed to save " << sessionsFile_.u8string() << "\n";
  }
}

void AppController::syncTimerSettings() {
  timer_.applySettings(settings_.get());
}

bool AppController::performAction(const std::string& action) {
  const auto guard = lock();
  return performAction(screens_.current(), action);
}

bool AppController::performAction(ScreenId screen, const std::string& action) {
  const auto guard = lock();
  lastAction_ = action;

  if (action.rfind("goto_", 0) == 0) {
    return screens_.navigateTo(action.substr(5));
  }

  switch (screen) {
    case ScreenId::Timer:
      return onTimerAction(action);
    case ScreenId::Settings:
      if (!onSettingsAction(action)) return false;
      syncTimerSettings();
      saveSettings();
      return true;
    case ScreenId::Sessions:
      return onSessionsAction(action);
    case ScreenId::About:
      return false;
  }
  return false;
}

void AppController::tick(int seconds) {
  const auto guard = lock();
  const auto before = timer_.snapshot();
  const bool completed = timer_.tick(seconds);
  if (completed && before.phase == TimerPhase::Focus) {
    sessions_.add(before.totalSeconds, true, "Focus complete", focusStartedAt_);
    focusStartedAt_.clear();
    saveSessions();
  }
}

bool AppController::onTimerAction(const std::string& action) {
  if (action == "start") {
    timer_.startFocus();
    focusStartedAt_ = SessionStore::nowIso8601();
    return true;
  }
  if (action == "pause") {
    timer_.pause();
    return true;
  }
  if (action == "resume") {
    timer_.resume();
    return true;
  }
  if (action == "reset") {
    timer_.reset();
    focusStartedAt_.clear();
    return true;
  }
  if (action == "skip") {
    const auto before = timer_.snapshot();
    const bool wasFocus = timer_.inFocusBlock();
    timer_.skip();
    if (wasFocus) {
      sessions_.add(before.totalSeconds - before.remainingSeconds, false, "Focus skipped", focusStartedAt_);
      saveSessions();
    }
    focusStartedAt_.clear();
    return true;
  }
  if (action == "start_break") {
    const auto& s = settings_.get();
    const bool longBreak =
        timer_.completedFocusCount() > 0 &&
        (timer_.completedFocusCount() % s.sessionsUntilLongBreak) == 0;
    timer_.startBreak(longBreak);
    focusStartedAt_.clear();
    return true;
  }
  return false;
}

bool AppController::onSettingsAction(const std::string& action) {
  const auto s = settings_.get();
  if (action == "theme_ember") {
    if (!settings_.setTheme("ember")) return false;
    return true;
  }
  if (action == "theme_frost") {
    if (!settings_.setTheme("frost")) return false;
    return true;
  }
  if (action == "theme_moss") {
    if (!settings_.setTheme("moss")) return false;
    return true;
  }
  if (action == "focus_plus") {
    if (!settings_.setFocusMinutes(s.focusMinutes + 1)) return false;
    return true;
  }
  if (action == "focus_minus") {
    if (!settings_.setFocusMinutes(s.focusMinutes - 1)) return false;
    return true;
  }
  if (action == "break_plus") {
    if (!settings_.setBreakMinutes(s.breakMinutes + 1)) return false;
    return true;
  }
  if (action == "break_minus") {
    if (!settings_.setBreakMinutes(s.breakMinutes - 1)) return false;
    return true;
  }
  if (action == "toggle_sound") {
    settings_.setSoundEnabled(!s.soundEnabled);
    return true;
  }
  return false;
}

bool AppController::onSessionsAction(const std::string& action) {
  if (action == "clear") {
    sessions_.clear();
    saveSessions();
    return true;
  }
  return false;
}

std::string AppController::jsonState() const {
  const auto guard = lock();
  const auto snap = timer_.snapshot();
  const auto screen = screens_.info(screens_.current());
  const auto settings = settings_.get();

  std::ostringstream out;
  out << "{"
      << "\"version\":\"" << HELIX_VERSION << "\","
      << "\"screen\":{"
      << "\"id\":\"" << screen.name << "\","
      << "\"title\":\"" << screen.title << "\","
      << "\"actions\":[";
  for (std::size_t i = 0; i < screen.actions.size(); ++i) {
    if (i) out << ",";
    out << "\"" << screen.actions[i] << "\"";
  }
  out << "]},"
      << "\"timer\":{"
      << "\"phase\":\"" << toString(snap.phase) << "\","
      << "\"remainingSeconds\":" << snap.remainingSeconds << ","
      << "\"totalSeconds\":" << snap.totalSeconds << ","
      << "\"completedFocusCount\":" << snap.completedFocusCount << ","
      << "\"running\":" << (snap.running ? "true" : "false")
      << "},"
      << "\"settings\":{"
      << "\"focusMinutes\":" << settings.focusMinutes << ","
      << "\"breakMinutes\":" << settings.breakMinutes << ","
      << "\"longBreakMinutes\":" << settings.longBreakMinutes << ","
      << "\"sessionsUntilLongBreak\":" << settings.sessionsUntilLongBreak << ","
      << "\"soundEnabled\":" << (settings.soundEnabled ? "true" : "false") << ","
      << "\"theme\":\"" << settings.theme << "\""
      << "},"
      << "\"sessions\":{"
      << "\"count\":" << sessions_.size() << ","
      << "\"totalFocusSeconds\":" << sessions_.totalFocusSeconds() << ","
      << "\"items\":[";
  const auto& items = sessions_.all();
  for (std::size_t i = 0; i < items.size(); ++i) {
    if (i) out << ",";
    out << "{"
        << "\"id\":\"" << items[i].id << "\","
        << "\"startedAt\":\"" << items[i].startedAt << "\","
        << "\"focusSeconds\":" << items[i].focusSeconds << ","
        << "\"completed\":" << (items[i].completed ? "true" : "false") << ","
        << "\"label\":\"" << jsonEscape(items[i].label) << "\""
        << "}";
  }
  out << "]},"
      << "\"lastAction\":\"" << jsonEscape(lastAction_) << "\""
      << "}";
  return out.str();
}

} // namespace helix

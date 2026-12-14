#include "helix/app_controller.hpp"

#include <sstream>

namespace helix {

AppController::AppController() {
  syncTimerSettings();
}

void AppController::syncTimerSettings() {
  timer_.applySettings(settings_.get());
}

bool AppController::performAction(const std::string& action) {
  return performAction(screens_.current(), action);
}

bool AppController::performAction(ScreenId screen, const std::string& action) {
  lastAction_ = action;

  if (action.rfind("goto_", 0) == 0) {
    return screens_.navigateTo(action.substr(5));
  }

  switch (screen) {
    case ScreenId::Timer:
      return onTimerAction(action);
    case ScreenId::Settings:
      return onSettingsAction(action);
    case ScreenId::Sessions:
      return onSessionsAction(action);
    case ScreenId::About:
      return false;
  }
  return false;
}

void AppController::tick(int seconds) {
  const auto before = timer_.snapshot();
  const bool completed = timer_.tick(seconds);
  if (completed && before.phase == TimerPhase::Focus) {
    sessions_.add(before.totalSeconds, true, "Focus complete");
  }
}

bool AppController::onTimerAction(const std::string& action) {
  if (action == "start") {
    timer_.startFocus();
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
    return true;
  }
  if (action == "skip") {
    const auto before = timer_.snapshot();
    timer_.skip();
    if (before.phase == TimerPhase::Focus ||
        (before.phase == TimerPhase::Paused && before.totalSeconds == settings_.get().focusMinutes * 60)) {
      sessions_.add(before.totalSeconds - before.remainingSeconds, true, "Focus skipped");
    }
    return true;
  }
  if (action == "start_break") {
    const auto& s = settings_.get();
    const bool longBreak =
        timer_.completedFocusCount() > 0 &&
        (timer_.completedFocusCount() % s.sessionsUntilLongBreak) == 0;
    timer_.startBreak(longBreak);
    return true;
  }
  return false;
}

bool AppController::onSettingsAction(const std::string& action) {
  const auto s = settings_.get();
  if (action == "theme_ember") {
    if (!settings_.setTheme("ember")) return false;
    syncTimerSettings();
    return true;
  }
  if (action == "theme_frost") {
    if (!settings_.setTheme("frost")) return false;
    syncTimerSettings();
    return true;
  }
  if (action == "theme_moss") {
    if (!settings_.setTheme("moss")) return false;
    syncTimerSettings();
    return true;
  }
  if (action == "focus_plus") {
    if (!settings_.setFocusMinutes(s.focusMinutes + 1)) return false;
    syncTimerSettings();
    return true;
  }
  if (action == "focus_minus") {
    if (!settings_.setFocusMinutes(s.focusMinutes - 1)) return false;
    syncTimerSettings();
    return true;
  }
  if (action == "break_plus") {
    if (!settings_.setBreakMinutes(s.breakMinutes + 1)) return false;
    syncTimerSettings();
    return true;
  }
  if (action == "break_minus") {
    if (!settings_.setBreakMinutes(s.breakMinutes - 1)) return false;
    syncTimerSettings();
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
    return true;
  }
  return false;
}

std::string AppController::jsonState() const {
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
        << "\"label\":\"" << items[i].label << "\""
        << "}";
  }
  out << "]},"
      << "\"lastAction\":\"" << lastAction_ << "\""
      << "}";
  return out.str();
}

} // namespace helix

#include "helix/app_controller.hpp"

#include <sstream>
#include <utility>

namespace helix {

AppController::AppController() {
  syncTimerSettings();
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
      return onSettingsAction(action);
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
  if (!timer_.tick(seconds)) {
    return;
  }
  if (before.block == TimerPhase::Focus) {
    sessions_.add(before.totalSeconds, true, "Focus complete");
  }
  lastCompletedBlock_ = before.block;
  ++completedBlockCount_;
  pendingAlerts_.push_back({before.block, settings_.get().soundEnabled});
}

std::vector<CompletionAlert> AppController::takeAlerts() {
  const auto guard = lock();
  return std::exchange(pendingAlerts_, {});
}

std::optional<TimerPhase> AppController::lastCompletedBlock() const {
  const auto guard = lock();
  return lastCompletedBlock_;
}

std::optional<NextStep> AppController::nextStep() const {
  const auto guard = lock();
  if (!lastCompletedBlock_) {
    return std::nullopt;
  }
  if (*lastCompletedBlock_ == TimerPhase::Break) {
    return NextStep{"Break complete, ready to focus?", "Start focus", "start"};
  }
  // The timer's own settings are the ones startBreak() will use.
  const auto& s = timer_.settings();
  if (longBreakDue()) {
    return NextStep{"Focus complete, take a " + std::to_string(s.longBreakMinutes) + " min long break",
                    "Start long break", "start_break"};
  }
  return NextStep{"Focus complete, take a " + std::to_string(s.breakMinutes) + " min break", "Start break",
                  "start_break"};
}

int AppController::completedBlockCount() const {
  const auto guard = lock();
  return completedBlockCount_;
}

bool AppController::longBreakDue() const {
  const auto guard = lock();
  const int count = timer_.completedFocusCount();
  return count > 0 && count % settings_.get().sessionsUntilLongBreak == 0;
}

bool AppController::onTimerAction(const std::string& action) {
  if (action == "start") {
    timer_.startFocus();
    lastCompletedBlock_.reset();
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
    lastCompletedBlock_.reset();
    return true;
  }
  if (action == "skip") {
    const auto before = timer_.snapshot();
    timer_.skip();
    if (before.block == TimerPhase::Focus) {
      sessions_.add(before.totalSeconds - before.remainingSeconds, true, "Focus skipped");
    }
    return true;
  }
  if (action == "start_break") {
    timer_.startBreak(longBreakDue());
    lastCompletedBlock_.reset();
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
        << "\"label\":\"" << items[i].label << "\""
        << "}";
  }
  out << "]},"
      << "\"lastCompletedBlock\":";
  if (lastCompletedBlock_) {
    out << "\"" << toString(*lastCompletedBlock_) << "\"";
  } else {
    out << "null";
  }
  out << ","
      << "\"lastAction\":\"" << lastAction_ << "\""
      << ",\"completedBlockCount\":" << completedBlockCount_
      << ",\"longBreakDue\":" << (longBreakDue() ? "true" : "false")
      << "}";
  return out.str();
}

} // namespace helix

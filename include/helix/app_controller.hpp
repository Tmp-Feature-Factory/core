#pragma once

#include "helix/screen_navigator.hpp"
#include "helix/session_store.hpp"
#include "helix/settings.hpp"
#include "helix/timer_engine.hpp"

#include <mutex>
#include <optional>
#include <string>
#include <vector>

namespace helix {

/**
 * Owns app state shared by GUI and headless HTTP API.
 *
 * The GUI loop and the HTTP thread use the same instance. Methods lock
 * themselves; hold lock() while using the direct accessors below, or to keep
 * several calls consistent with each other.
 */
class AppController {
public:
  AppController();

  [[nodiscard]] std::unique_lock<std::recursive_mutex> lock() const {
    return std::unique_lock<std::recursive_mutex>(mutex_);
  }

  // Direct accessors: not locked, see lock().
  ScreenNavigator& screens() { return screens_; }
  const ScreenNavigator& screens() const { return screens_; }
  TimerEngine& timer() { return timer_; }
  const TimerEngine& timer() const { return timer_; }
  SettingsStore& settings() { return settings_; }
  const SettingsStore& settings() const { return settings_; }
  SessionStore& sessions() { return sessions_; }
  const SessionStore& sessions() const { return sessions_; }

  /** Perform a named UI action for the current (or given) screen. */
  bool performAction(const std::string& action);
  bool performAction(ScreenId screen, const std::string& action);

  /** Advance timer; records the completed block, and a session after focus. */
  void tick(int seconds = 1);

  /** Return and forget the alerts of blocks completed since the last call. */
  std::vector<CompletionAlert> takeAlerts();

  /** Block that ran out last, until a block starts or the timer is reset. */
  std::optional<TimerPhase> lastCompletedBlock() const;

  /** Next step to offer while lastCompletedBlock() has a value. */
  std::optional<NextStep> nextStep() const;

  /** Blocks that ran out since launch. Skip and Reset do not count. */
  int completedBlockCount() const;

  /** Whether start_break would start a long break now. */
  bool longBreakDue() const;

  std::string jsonState() const;

private:
  void syncTimerSettings();
  bool onTimerAction(const std::string& action);
  bool onSettingsAction(const std::string& action);
  bool onSessionsAction(const std::string& action);

  ScreenNavigator screens_;
  SettingsStore settings_;
  TimerEngine timer_;
  SessionStore sessions_;
  std::string lastAction_;
  std::optional<TimerPhase> lastCompletedBlock_;
  int completedBlockCount_ = 0;
  std::vector<CompletionAlert> pendingAlerts_;
  mutable std::recursive_mutex mutex_;
};

} // namespace helix

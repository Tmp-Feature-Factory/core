#pragma once

#include "helix/screen_navigator.hpp"
#include "helix/session_store.hpp"
#include "helix/settings.hpp"
#include "helix/timer_engine.hpp"

#include <string>

namespace helix {

/** Owns app state shared by GUI and headless HTTP API. */
class AppController {
public:
  AppController();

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

  /** Advance timer; records a session when a focus phase completes. */
  void tick(int seconds = 1);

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
};

} // namespace helix

#pragma once

#include "helix/screen_navigator.hpp"
#include "helix/session_store.hpp"
#include "helix/settings.hpp"
#include "helix/timer_engine.hpp"

#include <filesystem>
#include <mutex>
#include <string>

namespace helix {

/** Owns app state shared by GUI and headless HTTP API. */
class AppController {
public:
  /** Keeps everything in memory. */
  AppController();
  /** Loads saved data from the folder and saves every change to it. An empty folder means memory only. */
  explicit AppController(const std::filesystem::path& dataDir);

  /**
   * The window and the automation port run on different threads. Actions, ticks and jsonState lock
   * themselves; hold this lock when using the accessors below while both are running.
   */
  std::unique_lock<std::recursive_mutex> lock() const { return std::unique_lock<std::recursive_mutex>(mutex_); }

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
  void saveSettings() const;
  void saveSessions() const;
  bool onTimerAction(const std::string& action);
  bool onSettingsAction(const std::string& action);
  bool onSessionsAction(const std::string& action);

  ScreenNavigator screens_;
  SettingsStore settings_;
  TimerEngine timer_;
  SessionStore sessions_;
  std::string lastAction_;
  std::string focusStartedAt_; // start of the current focus block
  std::filesystem::path settingsFile_; // empty = not saved
  std::filesystem::path sessionsFile_; // empty = not saved
  mutable std::recursive_mutex mutex_;
};

} // namespace helix

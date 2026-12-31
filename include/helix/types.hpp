#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace helix {

enum class ScreenId {
  Timer = 0,
  Sessions = 1,
  Settings = 2,
  About = 3,
};

enum class TimerPhase {
  Idle = 0,
  Focus = 1,
  Break = 2,
  Paused = 3,
};

struct Settings {
  int focusMinutes = 25;
  int breakMinutes = 5;
  int longBreakMinutes = 15;
  int sessionsUntilLongBreak = 4;
  bool soundEnabled = true;
  std::string theme = "ember"; // ember | frost | moss
};

struct SessionRecord {
  std::string id;
  std::string startedAt; // ISO-8601
  int focusSeconds = 0;
  bool completed = false;
  std::string label;
};

struct TimerSnapshot {
  TimerPhase phase = TimerPhase::Idle;
  TimerPhase block = TimerPhase::Idle; // Focus or Break, kept while paused
  int remainingSeconds = 0;
  int totalSeconds = 0;
  int completedFocusCount = 0;
  bool running = false;
};

/** One block that ran out. `soundEnabled` is the setting at that moment. */
struct CompletionAlert {
  TimerPhase block = TimerPhase::Idle;
  bool soundEnabled = true;
};

struct AlertEffects {
  bool playSound = false;
  bool requestAttention = false;
};

inline AlertEffects alertEffects(const CompletionAlert& alert, bool windowActive) {
  return {alert.soundEnabled, !windowActive};
}

/** What the Timer screen offers after a block ran out. */
struct NextStep {
  std::string message;
  std::string buttonLabel;
  std::string action;
};

struct ScreenInfo {
  ScreenId id;
  std::string name;
  std::string title;
  std::vector<std::string> actions;
};

inline const char* toString(ScreenId id) {
  switch (id) {
    case ScreenId::Timer: return "timer";
    case ScreenId::Sessions: return "sessions";
    case ScreenId::Settings: return "settings";
    case ScreenId::About: return "about";
  }
  return "unknown";
}

inline const char* toString(TimerPhase phase) {
  switch (phase) {
    case TimerPhase::Idle: return "idle";
    case TimerPhase::Focus: return "focus";
    case TimerPhase::Break: return "break";
    case TimerPhase::Paused: return "paused";
  }
  return "unknown";
}

inline ScreenId screenFromString(const std::string& name) {
  if (name == "sessions") return ScreenId::Sessions;
  if (name == "settings") return ScreenId::Settings;
  if (name == "about") return ScreenId::About;
  return ScreenId::Timer;
}

} // namespace helix

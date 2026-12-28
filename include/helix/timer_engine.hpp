#pragma once

#include "helix/types.hpp"

namespace helix {

class TimerEngine {
public:
  explicit TimerEngine(Settings settings = {});

  void applySettings(const Settings& settings);
  const Settings& settings() const { return settings_; }

  void startFocus();
  void startBreak(bool longBreak = false);
  void pause();
  void resume();
  void reset();
  void skip();

  /** Advance the clock by `seconds`. Returns true if a phase completed. */
  bool tick(int seconds = 1);

  TimerSnapshot snapshot() const;
  /** True during a focus block, including while it is paused. */
  bool inFocusBlock() const;
  int completedFocusCount() const { return completedFocusCount_; }

private:
  Settings settings_;
  TimerPhase phase_ = TimerPhase::Idle;
  TimerPhase pausedPhase_ = TimerPhase::Idle; // phase to return to on resume
  int remainingSeconds_ = 0;
  int totalSeconds_ = 0;
  int completedFocusCount_ = 0;
  bool running_ = false;
};

} // namespace helix

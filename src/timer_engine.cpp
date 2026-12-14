#include "helix/timer_engine.hpp"

namespace helix {

TimerEngine::TimerEngine(Settings settings) : settings_(std::move(settings)) {}

void TimerEngine::applySettings(const Settings& settings) {
  settings_ = settings;
  if (phase_ == TimerPhase::Idle) {
    remainingSeconds_ = 0;
    totalSeconds_ = 0;
  }
}

void TimerEngine::startFocus() {
  phase_ = TimerPhase::Focus;
  totalSeconds_ = settings_.focusMinutes * 60;
  remainingSeconds_ = totalSeconds_;
  running_ = true;
}

void TimerEngine::startBreak(bool longBreak) {
  phase_ = TimerPhase::Break;
  const int minutes = longBreak ? settings_.longBreakMinutes : settings_.breakMinutes;
  totalSeconds_ = minutes * 60;
  remainingSeconds_ = totalSeconds_;
  running_ = true;
}

void TimerEngine::pause() {
  if (running_ && (phase_ == TimerPhase::Focus || phase_ == TimerPhase::Break)) {
    running_ = false;
    phase_ = TimerPhase::Paused;
  }
}

void TimerEngine::resume() {
  if (phase_ == TimerPhase::Paused && remainingSeconds_ > 0) {
    // Infer prior phase from completed count / remaining — treat as focus if total matches focus.
    if (totalSeconds_ == settings_.focusMinutes * 60) {
      phase_ = TimerPhase::Focus;
    } else {
      phase_ = TimerPhase::Break;
    }
    running_ = true;
  }
}

void TimerEngine::reset() {
  phase_ = TimerPhase::Idle;
  remainingSeconds_ = 0;
  totalSeconds_ = 0;
  running_ = false;
}

void TimerEngine::skip() {
  remainingSeconds_ = 0;
  running_ = false;
  if (phase_ == TimerPhase::Focus || (phase_ == TimerPhase::Paused && totalSeconds_ == settings_.focusMinutes * 60)) {
    ++completedFocusCount_;
    phase_ = TimerPhase::Idle;
  } else {
    phase_ = TimerPhase::Idle;
  }
}

bool TimerEngine::tick(int seconds) {
  if (!running_ || seconds <= 0) {
    return false;
  }
  remainingSeconds_ -= seconds;
  if (remainingSeconds_ > 0) {
    return false;
  }
  remainingSeconds_ = 0;
  running_ = false;
  if (phase_ == TimerPhase::Focus) {
    ++completedFocusCount_;
    phase_ = TimerPhase::Idle;
    return true;
  }
  phase_ = TimerPhase::Idle;
  return true;
}

TimerSnapshot TimerEngine::snapshot() const {
  TimerSnapshot snap;
  snap.phase = phase_;
  snap.remainingSeconds = remainingSeconds_;
  snap.totalSeconds = totalSeconds_;
  snap.completedFocusCount = completedFocusCount_;
  snap.running = running_;
  return snap;
}

} // namespace helix

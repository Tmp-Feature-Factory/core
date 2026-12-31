#pragma once

#include "helix/types.hpp"

#include <condition_variable>
#include <mutex>
#include <optional>
#include <thread>

namespace helix {

/**
 * Plays completion tones without blocking the caller.
 *
 * Opening and starting an audio device can take about half a second, so a
 * worker thread does it. The device is open only while a tone plays: that lets
 * the computer sleep, and always uses the current output device.
 */
class ChimePlayer {
public:
  ChimePlayer();
  ~ChimePlayer();

  ChimePlayer(const ChimePlayer&) = delete;
  ChimePlayer& operator=(const ChimePlayer&) = delete;

  /** Request a tone. Replaces a request that has not started yet. */
  void play(TimerPhase block);

private:
  void run();
  bool playNow(TimerPhase block);

  std::mutex mutex_;
  std::condition_variable wake_;
  std::optional<TimerPhase> requested_;
  bool quit_ = false;
  std::thread worker_; // last: starts once the members above exist
};

} // namespace helix

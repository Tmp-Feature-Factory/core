#include <catch2/catch_test_macros.hpp>

#include "helix/timer_engine.hpp"

TEST_CASE("TimerEngine starts a focus session", "[timer]") {
  helix::TimerEngine engine;
  engine.startFocus();
  const auto snap = engine.snapshot();
  REQUIRE(snap.phase == helix::TimerPhase::Focus);
  REQUIRE(snap.running);
  REQUIRE(snap.remainingSeconds == 25 * 60);
}

TEST_CASE("TimerEngine completes focus after ticks", "[timer]") {
  helix::Settings settings;
  settings.focusMinutes = 1;
  helix::TimerEngine engine(settings);
  engine.startFocus();
  REQUIRE_FALSE(engine.tick(30));
  REQUIRE(engine.snapshot().remainingSeconds == 30);
  REQUIRE(engine.tick(30));
  REQUIRE(engine.snapshot().phase == helix::TimerPhase::Idle);
  REQUIRE(engine.completedFocusCount() == 1);
}

TEST_CASE("TimerEngine pause and resume", "[timer]") {
  helix::TimerEngine engine;
  engine.startFocus();
  engine.pause();
  REQUIRE(engine.snapshot().phase == helix::TimerPhase::Paused);
  REQUIRE_FALSE(engine.snapshot().running);
  engine.resume();
  REQUIRE(engine.snapshot().phase == helix::TimerPhase::Focus);
  REQUIRE(engine.snapshot().running);
}

TEST_CASE("TimerEngine long break duration", "[timer]") {
  helix::Settings settings;
  settings.breakMinutes = 5;
  settings.longBreakMinutes = 15;
  helix::TimerEngine engine(settings);
  engine.startBreak(true);
  REQUIRE(engine.snapshot().remainingSeconds == 15 * 60);
}

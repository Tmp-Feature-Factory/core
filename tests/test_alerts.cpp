#include <catch2/catch_test_macros.hpp>

#include "helix/app_controller.hpp"

#include <atomic>
#include <string>
#include <thread>

using helix::AppController;
using helix::ScreenId;
using helix::TimerPhase;

namespace {

constexpr int kPastEnd = 9999;

/** 1 min focus, 2 min break, 3 min long break every 4 focus blocks. */
void useShortBlocks(AppController& app) {
  helix::Settings s;
  s.focusMinutes = 1;
  s.breakMinutes = 2;
  s.longBreakMinutes = 3;
  s.sessionsUntilLongBreak = 4;
  app.settings().set(s);
  app.timer().applySettings(s);
}

void complete(AppController& app, const char* startAction) {
  REQUIRE(app.performAction(ScreenId::Timer, startAction));
  app.tick(kPastEnd);
}

void requireOneAlert(AppController& app, TimerPhase block) {
  const auto alerts = app.takeAlerts();
  REQUIRE(alerts.size() == 1);
  CHECK(alerts[0].block == block);
  CHECK(app.takeAlerts().empty());
}

bool stateHas(const AppController& app, const std::string& value) {
  return app.jsonState().find("\"lastCompletedBlock\":" + value + ",") != std::string::npos;
}

} // namespace

TEST_CASE("TC-01 focus alerts once, when time reaches zero", "[alerts]") {
  AppController app;
  useShortBlocks(app);
  app.performAction("start");
  app.tick(59);
  CHECK(app.takeAlerts().empty());
  app.tick(1);
  requireOneAlert(app, TimerPhase::Focus);
  app.tick(10);
  CHECK(app.takeAlerts().empty());
}

TEST_CASE("TC-02 short and long breaks alert once", "[alerts]") {
  AppController app;
  useShortBlocks(app);
  app.performAction("start_break");
  REQUIRE(app.timer().snapshot().totalSeconds == 120);
  app.tick(120);
  requireOneAlert(app, TimerPhase::Break);

  for (int i = 0; i < 4; ++i) {
    app.performAction("start");
    app.performAction("skip");
  }
  app.performAction("start_break");
  REQUIRE(app.timer().snapshot().totalSeconds == 180);
  app.tick(180);
  requireOneAlert(app, TimerPhase::Break);
}

TEST_CASE("TC-03 a tick past the end alerts once", "[alerts]") {
  AppController app;
  useShortBlocks(app);
  complete(app, "start");
  requireOneAlert(app, TimerPhase::Focus);
  complete(app, "start_break");
  requireOneAlert(app, TimerPhase::Break);
}

TEST_CASE("TC-04 TC-05 reset and skip never alert", "[alerts]") {
  for (const char* start : {"start", "start_break"}) {
    for (const bool paused : {false, true}) {
      for (const char* end : {"reset", "skip"}) {
        CAPTURE(start, paused, end);
        AppController app;
        useShortBlocks(app);
        app.performAction(start);
        if (paused) app.performAction("pause");
        app.performAction(end);
        app.tick(kPastEnd);
        CHECK(app.takeAlerts().empty());
        CHECK_FALSE(app.lastCompletedBlock());
      }
    }
  }
}

TEST_CASE("TC-06 no alert in standby, while paused, or for empty ticks", "[alerts]") {
  AppController app;
  useShortBlocks(app);
  app.tick(kPastEnd);
  CHECK(app.takeAlerts().empty());

  app.performAction("start");
  app.tick(0);
  app.tick(-1);
  CHECK(app.timer().snapshot().remainingSeconds == 60);
  app.performAction("pause");
  app.tick(kPastEnd);
  CHECK(app.timer().snapshot().remainingSeconds == 60);
  CHECK(app.takeAlerts().empty());
}

TEST_CASE("TC-07 TC-08 a resumed block alerts with its own type", "[alerts]") {
  for (const bool focus : {true, false}) {
    CAPTURE(focus);
    AppController app;
    useShortBlocks(app);
    app.performAction("goto_settings");
    app.performAction("focus_plus"); // focus is now as long as the break
    app.performAction("goto_timer");
    app.performAction(focus ? "start" : "start_break");
    app.performAction("pause");
    app.performAction(ScreenId::Settings, focus ? "focus_plus" : "break_plus");
    app.performAction("resume");
    app.tick(kPastEnd);
    requireOneAlert(app, focus ? TimerPhase::Focus : TimerPhase::Break);
  }
}

TEST_CASE("TC-10 unread alerts are kept in order", "[alerts]") {
  AppController app;
  useShortBlocks(app);
  complete(app, "start");
  complete(app, "start_break");
  const auto alerts = app.takeAlerts();
  REQUIRE(alerts.size() == 2);
  CHECK(alerts[0].block == TimerPhase::Focus);
  CHECK(alerts[1].block == TimerPhase::Break);
  CHECK(app.takeAlerts().empty());
}

TEST_CASE("A reset right after completion still alerts once", "[alerts]") {
  AppController app;
  useShortBlocks(app);
  complete(app, "start");
  app.performAction("reset");
  requireOneAlert(app, TimerPhase::Focus);
}

TEST_CASE("TC-11 TC-17 sound follows the setting, attention follows the window", "[alerts]") {
  for (const auto block : {TimerPhase::Focus, TimerPhase::Break}) {
    for (const bool sound : {true, false}) {
      for (const bool active : {true, false}) {
        CAPTURE(helix::toString(block), sound, active);
        const auto effects = helix::alertEffects({block, sound}, active);
        CHECK(effects.playSound == sound);
        CHECK(effects.requestAttention == !active);
      }
    }
  }

  AppController app;
  useShortBlocks(app);
  app.settings().setSoundEnabled(false);
  complete(app, "start");
  CHECK(app.nextStep()); // the message does not depend on sound
}

TEST_CASE("TC-12 the sound setting at completion applies", "[alerts]") {
  for (const bool initial : {true, false}) {
    CAPTURE(initial);
    AppController app;
    useShortBlocks(app);
    app.settings().setSoundEnabled(initial);
    app.performAction("start");
    app.performAction(ScreenId::Settings, "toggle_sound");
    app.tick(kPastEnd);
    app.performAction(ScreenId::Settings, "toggle_sound"); // too late to matter
    const auto alerts = app.takeAlerts();
    REQUIRE(alerts.size() == 1);
    CHECK(alerts[0].soundEnabled == !initial);
  }
}

TEST_CASE("TC-20 focus completion offers the configured break", "[next-step]") {
  AppController app;
  useShortBlocks(app);
  CHECK_FALSE(app.nextStep());
  complete(app, "start");
  REQUIRE(app.nextStep());
  CHECK(app.nextStep()->message == "Focus complete, take a 2 min break");
  CHECK(app.nextStep()->buttonLabel == "Start break");
  CHECK(app.nextStep()->action == "start_break");

  auto s = app.settings().get();
  s.breakMinutes = 7;
  app.settings().set(s);
  app.timer().applySettings(s);
  complete(app, "start");
  CHECK(app.nextStep()->message == "Focus complete, take a 7 min break");
}

TEST_CASE("TC-21 the long break is offered after the 4th focus only", "[next-step]") {
  AppController app;
  useShortBlocks(app);
  for (int i = 1; i <= 5; ++i) {
    CAPTURE(i);
    complete(app, "start");
    REQUIRE(app.nextStep());
    CHECK(app.nextStep()->message == (i == 4 ? "Focus complete, take a 3 min long break"
                                             : "Focus complete, take a 2 min break"));
    CHECK(app.nextStep()->buttonLabel == (i == 4 ? "Start long break" : "Start break"));
  }
}

TEST_CASE("TC-22 skipped focus blocks count toward the long break", "[next-step]") {
  AppController app;
  useShortBlocks(app);
  for (int i = 0; i < 3; ++i) {
    app.performAction("start");
    app.performAction("skip");
  }
  complete(app, "start");
  REQUIRE(app.nextStep());
  CHECK(app.nextStep()->message == "Focus complete, take a 3 min long break");
}

TEST_CASE("TC-23 break completion offers focus", "[next-step]") {
  AppController app;
  useShortBlocks(app);
  complete(app, "start_break");
  REQUIRE(app.nextStep());
  CHECK(app.nextStep()->message == "Break complete, ready to focus?");
  CHECK(app.nextStep()->buttonLabel == "Start focus");
  CHECK(app.nextStep()->action == "start");
}

TEST_CASE("TC-24 the offered action starts the block shown", "[next-step]") {
  AppController app;
  useShortBlocks(app);
  for (int i = 1; i <= 4; ++i) {
    CAPTURE(i);
    complete(app, "start");
    REQUIRE(app.performAction(app.nextStep()->action));
    CHECK(app.timer().snapshot().phase == TimerPhase::Break);
    CHECK(app.timer().snapshot().totalSeconds == (i == 4 ? 180 : 120));

    app.tick(kPastEnd);
    REQUIRE(app.performAction(app.nextStep()->action));
    CHECK(app.timer().snapshot().phase == TimerPhase::Focus);
    CHECK(app.timer().snapshot().totalSeconds == 60);
    app.performAction("reset");
  }
}

TEST_CASE("TC-25 starting a block or resetting clears the message", "[next-step]") {
  for (const char* action : {"start", "start_break", "reset"}) {
    CAPTURE(action);
    AppController app;
    useShortBlocks(app);
    complete(app, "start");
    REQUIRE(app.nextStep());
    app.performAction(action);
    CHECK_FALSE(app.nextStep());
  }
}

TEST_CASE("Skip in standby keeps the message and adds no alert", "[alerts][next-step]") {
  for (const char* start : {"start", "start_break"}) {
    CAPTURE(start);
    AppController app;
    useShortBlocks(app);
    complete(app, start);
    app.takeAlerts();
    const auto completed = app.lastCompletedBlock();
    const auto message = app.nextStep()->message;
    const auto focusCount = app.timer().snapshot().completedFocusCount;
    const auto sessionCount = app.sessions().size();

    REQUIRE(app.performAction(ScreenId::Timer, "skip"));
    app.tick(kPastEnd);

    CHECK(app.takeAlerts().empty());
    CHECK(app.lastCompletedBlock() == completed);
    REQUIRE(app.nextStep());
    CHECK(app.nextStep()->message == message);
    CHECK(app.timer().snapshot().phase == TimerPhase::Idle);
    CHECK(app.timer().snapshot().completedFocusCount == focusCount);
    CHECK(app.sessions().size() == sessionCount);
  }
}

TEST_CASE("TC-26 the message follows length changes", "[next-step]") {
  AppController app;
  useShortBlocks(app);
  complete(app, "start");
  REQUIRE(app.performAction(ScreenId::Settings, "break_plus"));
  CHECK(app.nextStep()->message == "Focus complete, take a 3 min break");
  app.performAction(app.nextStep()->action);
  CHECK(app.timer().snapshot().totalSeconds == 180);

  for (int i = 0; i < 3; ++i) complete(app, "start");
  auto s = app.settings().get();
  s.longBreakMinutes = 9;
  app.settings().set(s);
  app.timer().applySettings(s);
  CHECK(app.nextStep()->message == "Focus complete, take a 9 min long break");
  app.performAction(app.nextStep()->action);
  CHECK(app.timer().snapshot().totalSeconds == 540);
}

TEST_CASE("TC-30 state reports the last completed block", "[alerts][state]") {
  AppController app;
  useShortBlocks(app);
  CHECK(stateHas(app, "null"));
  complete(app, "start");
  CHECK(stateHas(app, "\"focus\""));
  app.performAction("start_break");
  CHECK(stateHas(app, "null"));
  app.tick(kPastEnd);
  CHECK(stateHas(app, "\"break\""));
  app.performAction("reset");
  CHECK(stateHas(app, "null"));
}

// Meaningful under ThreadSanitizer; elsewhere it still checks the alert count.
TEST_CASE("TC-33 concurrent use loses no alert", "[alerts][race]") {
  constexpr int kRounds = 300;
  AppController app;
  useShortBlocks(app);

  std::atomic<int> breaksCompleted{0};
  std::atomic<int> running{2};

  std::thread timerThread([&] {
    for (int i = 0; i < kRounds; ++i) {
      app.performAction(ScreenId::Timer, "start");
      app.tick(kPastEnd);
      app.performAction(ScreenId::Timer, "skip");
    }
    --running;
  });
  std::thread apiThread([&] {
    for (int i = 0; i < kRounds; ++i) {
      {
        const auto guard = app.lock();
        app.performAction(ScreenId::Timer, "start_break");
        app.tick(kPastEnd);
        ++breaksCompleted;
        app.screens().navigateTo(i % 2 ? ScreenId::Settings : ScreenId::Timer);
      }
      app.performAction(ScreenId::Settings, i % 2 ? "break_plus" : "break_minus");
      app.performAction(ScreenId::Settings, "toggle_sound");
      app.jsonState();
    }
    --running;
  });

  int focusAlerts = 0;
  int breakAlerts = 0;
  const auto consume = [&] {
    for (const auto& alert : app.takeAlerts()) {
      ++(alert.block == TimerPhase::Focus ? focusAlerts : breakAlerts);
    }
  };
  while (running > 0) {
    consume();
    app.nextStep();
    app.lastCompletedBlock();
  }
  timerThread.join();
  apiThread.join();
  consume();

  int focusCompleted = 0;
  for (const auto& session : app.sessions().all()) {
    if (session.label == "Focus complete") ++focusCompleted;
  }
  CHECK(focusAlerts == focusCompleted);
  CHECK(breakAlerts == breaksCompleted);
}

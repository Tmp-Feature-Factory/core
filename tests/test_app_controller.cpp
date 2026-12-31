#include <catch2/catch_test_macros.hpp>

#include "helix/app_controller.hpp"

TEST_CASE("AppController navigates via actions", "[app]") {
  helix::AppController app;
  REQUIRE(app.performAction("goto_settings"));
  REQUIRE(app.screens().current() == helix::ScreenId::Settings);
  REQUIRE(app.performAction("theme_frost"));
  REQUIRE(app.settings().get().theme == "frost");
  REQUIRE(app.performAction("goto_timer"));
  REQUIRE(app.screens().current() == helix::ScreenId::Timer);
}

TEST_CASE("AppController records session when focus completes", "[app]") {
  helix::AppController app;
  app.settings().setFocusMinutes(1);
  app.timer().applySettings(app.settings().get());
  REQUIRE(app.performAction("start"));
  app.tick(60);
  REQUIRE(app.sessions().size() == 1);
  REQUIRE(app.sessions().all().front().completed);
}

TEST_CASE("AppController jsonState includes screen and timer", "[app]") {
  helix::AppController app;
  const auto json = app.jsonState();
  REQUIRE(json.find("\"screen\"") != std::string::npos);
  REQUIRE(json.find("\"timer\"") != std::string::npos);
  REQUIRE(json.find("\"version\"") != std::string::npos);
}

namespace {

/** Focus and break share a length, so the block type cannot be guessed from it. */
void useEqualLengths(helix::AppController& app) {
  helix::Settings s;
  s.focusMinutes = 2;
  s.breakMinutes = 2;
  app.settings().set(s);
  app.timer().applySettings(app.settings().get());
}

} // namespace

TEST_CASE("TC-07 paused break resumes as a break when lengths are equal", "[app][block]") {
  helix::AppController app;
  useEqualLengths(app);
  app.performAction("start_break");
  app.performAction("pause");
  app.performAction("resume");
  CHECK(app.timer().snapshot().phase == helix::TimerPhase::Break);
  app.tick(120);
  CHECK(app.sessions().size() == 0);
  CHECK(app.timer().completedFocusCount() == 0);
}

TEST_CASE("TC-08 paused focus stays focus when its length setting changes", "[app][block]") {
  helix::AppController app;
  useEqualLengths(app);
  app.performAction("start");
  app.performAction("pause");
  app.performAction("goto_settings");
  REQUIRE(app.performAction("focus_plus"));
  app.performAction("goto_timer");
  app.performAction("resume");
  CHECK(app.timer().snapshot().phase == helix::TimerPhase::Focus);
  app.tick(120);
  CHECK(app.sessions().size() == 1);
  CHECK(app.timer().completedFocusCount() == 1);
}

TEST_CASE("TC-09 skipping a paused break records no focus when lengths are equal", "[app][block]") {
  helix::AppController app;
  useEqualLengths(app);
  app.performAction("start_break");
  app.performAction("pause");
  app.performAction("skip");
  CHECK(app.sessions().size() == 0);
  CHECK(app.timer().completedFocusCount() == 0);
}

namespace {

/** One-minute blocks, long break after two focus blocks. */
void useShortBlocks(helix::AppController& app) {
  helix::Settings s;
  s.focusMinutes = 1;
  s.breakMinutes = 1;
  s.longBreakMinutes = 3;
  s.sessionsUntilLongBreak = 2;
  app.settings().set(s);
  app.timer().applySettings(app.settings().get());
}

bool contains(const std::string& text, const std::string& part) {
  return text.find(part) != std::string::npos;
}

} // namespace

TEST_CASE("completedBlockCount counts two focus completions in a row", "[app][count]") {
  helix::AppController app;
  useShortBlocks(app);
  CHECK(app.completedBlockCount() == 0);
  CHECK(contains(app.jsonState(), "\"completedBlockCount\":0"));

  app.performAction("start");
  app.tick(60);
  app.performAction("start");
  app.tick(60);
  CHECK(app.completedBlockCount() == 2);
  CHECK(contains(app.jsonState(), "\"completedBlockCount\":2"));

  app.tick(60); // standby: nothing runs out
  CHECK(app.completedBlockCount() == 2);
}

TEST_CASE("completedBlockCount ignores skip, reset and paused time", "[app][count]") {
  helix::AppController app;
  useShortBlocks(app);
  app.performAction("start");
  app.performAction("skip");
  app.performAction("start_break");
  app.performAction("reset");
  app.performAction("start");
  app.performAction("pause");
  app.tick(600);
  CHECK(app.completedBlockCount() == 0);

  app.performAction("resume");
  app.tick(60);
  CHECK(app.completedBlockCount() == 1);
}

TEST_CASE("longBreakDue matches the offer and the break that starts", "[app][longbreak]") {
  helix::AppController app;
  useShortBlocks(app);
  CHECK_FALSE(app.longBreakDue());
  CHECK(contains(app.jsonState(), "\"longBreakDue\":false"));

  app.performAction("start");
  app.tick(60);
  CHECK_FALSE(app.longBreakDue());
  REQUIRE(app.nextStep());
  CHECK(app.nextStep()->message == "Focus complete, take a 1 min break");

  app.performAction("start");
  app.tick(60);
  CHECK(app.longBreakDue());
  CHECK(contains(app.jsonState(), "\"longBreakDue\":true"));
  REQUIRE(app.nextStep());
  CHECK(app.nextStep()->message == "Focus complete, take a 3 min long break");

  app.performAction("start_break");
  CHECK(app.timer().snapshot().totalSeconds == 3 * 60);
}

TEST_CASE("jsonState keeps existing fields ahead of the new ones", "[app][state]") {
  helix::AppController app;
  const auto json = app.jsonState();
  const auto lastAction = json.find("\"lastAction\"");
  REQUIRE(lastAction != std::string::npos);
  CHECK(json.find("\"lastCompletedBlock\":null") < lastAction);
  CHECK(json.find("\"completedBlockCount\"") > lastAction);
  CHECK(json.find("\"longBreakDue\"") > lastAction);
}

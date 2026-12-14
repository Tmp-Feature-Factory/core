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

#include <catch2/catch_test_macros.hpp>

#include "helix/screen_navigator.hpp"

TEST_CASE("ScreenNavigator defaults to timer", "[screens]") {
  helix::ScreenNavigator nav;
  REQUIRE(nav.current() == helix::ScreenId::Timer);
  REQUIRE(nav.info(nav.current()).title == "Focus Timer");
}

TEST_CASE("ScreenNavigator switches screens and goBack", "[screens]") {
  helix::ScreenNavigator nav;
  REQUIRE(nav.navigateTo("settings"));
  REQUIRE(nav.current() == helix::ScreenId::Settings);
  REQUIRE(nav.goBack());
  REQUIRE(nav.current() == helix::ScreenId::Timer);
}

TEST_CASE("ScreenNavigator catalog lists four screens", "[screens]") {
  helix::ScreenNavigator nav;
  const auto catalog = nav.catalog();
  REQUIRE(catalog.size() == 4);
  REQUIRE(catalog[0].name == "timer");
  REQUIRE(catalog[1].name == "sessions");
  REQUIRE(catalog[2].name == "settings");
  REQUIRE(catalog[3].name == "about");
}

#include <catch2/catch_test_macros.hpp>

#include "helix/settings.hpp"

TEST_CASE("SettingsStore validates themes", "[settings]") {
  helix::SettingsStore store;
  REQUIRE(store.setTheme("frost"));
  REQUIRE(store.get().theme == "frost");
  REQUIRE_FALSE(store.setTheme("neon"));
  REQUIRE(store.get().theme == "frost");
}

TEST_CASE("SettingsStore clamps via set()", "[settings]") {
  helix::SettingsStore store;
  helix::Settings s;
  s.focusMinutes = 999;
  s.theme = "nope";
  store.set(s);
  REQUIRE(store.get().focusMinutes == 120);
  REQUIRE(store.get().theme == "ember");
}

TEST_CASE("SettingsStore rejects out-of-range minutes", "[settings]") {
  helix::SettingsStore store;
  REQUIRE_FALSE(store.setFocusMinutes(0));
  REQUIRE_FALSE(store.setBreakMinutes(100));
  REQUIRE(store.setFocusMinutes(30));
  REQUIRE(store.get().focusMinutes == 30);
}

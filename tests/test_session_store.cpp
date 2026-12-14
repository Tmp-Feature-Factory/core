#include <catch2/catch_test_macros.hpp>

#include "helix/session_store.hpp"

TEST_CASE("SessionStore records and totals focus time", "[sessions]") {
  helix::SessionStore store;
  store.add(1500, true, "Deep work");
  store.add(600, false, "Interrupted");
  REQUIRE(store.size() == 2);
  REQUIRE(store.totalFocusSeconds() == 2100);
  REQUIRE(store.all().front().id == "sess-2");
}

TEST_CASE("SessionStore clear empties history", "[sessions]") {
  helix::SessionStore store;
  store.add(100, true);
  store.clear();
  REQUIRE(store.size() == 0);
  REQUIRE(store.totalFocusSeconds() == 0);
}

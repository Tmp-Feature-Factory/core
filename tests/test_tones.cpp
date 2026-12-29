#include <catch2/catch_test_macros.hpp>

#include "helix/tones.hpp"

#include <algorithm>
#include <cmath>
#include <vector>

namespace {

constexpr int kRate = 48000;

/** Rising zero crossings in a range: proportional to its main frequency. */
int crossings(const std::vector<float>& s, std::size_t from, std::size_t to) {
  int count = 0;
  for (std::size_t i = from + 1; i < to; ++i) {
    if (s[i - 1] < 0.0f && s[i] >= 0.0f) ++count;
  }
  return count;
}

} // namespace

TEST_CASE("TC-13 completion tones are short, audible and distinct", "[tones]") {
  const auto focus = helix::completionTone(helix::TimerPhase::Focus, kRate);
  const auto rest = helix::completionTone(helix::TimerPhase::Break, kRate);

  for (const auto& tone : {focus, rest}) {
    REQUIRE_FALSE(tone.empty());
    CHECK(tone.size() <= 2u * kRate);
    float peak = 0.0f;
    for (const float v : tone) peak = std::max(peak, std::fabs(v));
    CHECK(peak > 0.1f);
    CHECK(peak <= 1.0f);
    CHECK(std::fabs(tone.front()) < 0.01f);
    CHECK(std::fabs(tone.back()) < 0.01f);
  }

  const auto half = focus.size() / 2;
  CHECK(crossings(focus, 0, half) < crossings(focus, half, focus.size()));
  CHECK(crossings(rest, 0, half) > crossings(rest, half, rest.size()));
}

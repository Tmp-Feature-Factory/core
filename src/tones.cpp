#include "helix/tones.hpp"

#include <algorithm>
#include <cmath>

namespace helix {

std::vector<float> completionTone(TimerPhase block, int sampleRate) {
  constexpr double kTwoPi = 6.283185307179586;
  constexpr double kLow = 523.25;  // C5
  constexpr double kHigh = 783.99; // G5
  constexpr double kNoteSeconds = 0.4;
  constexpr double kAttackSeconds = 0.01;
  constexpr double kReleaseSeconds = 0.08;
  constexpr double kVolume = 0.25;

  const bool rising = block == TimerPhase::Focus;
  const double notes[] = {rising ? kLow : kHigh, rising ? kHigh : kLow};
  const int noteSamples = static_cast<int>(kNoteSeconds * sampleRate);

  std::vector<float> samples;
  samples.reserve(static_cast<std::size_t>(noteSamples) * 2);
  for (const double frequency : notes) {
    for (int i = 0; i < noteSamples; ++i) {
      const double t = static_cast<double>(i) / sampleRate;
      // Fade both ends to zero, otherwise the note clicks.
      const double fade = std::min({1.0, t / kAttackSeconds, (kNoteSeconds - t) / kReleaseSeconds});
      const double decay = std::exp(-4.0 * t);
      samples.push_back(static_cast<float>(kVolume * fade * decay * std::sin(kTwoPi * frequency * t)));
    }
  }
  return samples;
}

} // namespace helix

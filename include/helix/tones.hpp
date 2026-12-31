#pragma once

#include "helix/types.hpp"

#include <vector>

namespace helix {

/** Mono samples of the completion sound: rising after focus, falling after a break. */
std::vector<float> completionTone(TimerPhase block, int sampleRate);

} // namespace helix

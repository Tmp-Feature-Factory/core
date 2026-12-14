#pragma once

#include "helix/app_controller.hpp"

namespace helix {

/** Native ImGui desktop shell (macOS / Windows / Linux). */
int runDesktopApp(AppController& app, const char* title);

} // namespace helix

#pragma once

#include "helix/app_controller.hpp"

namespace helix {

/** Native ImGui desktop shell (macOS / Windows / Linux). */
int runDesktopApp(AppController& app, const char* title);

/**
 * Render each product screen once (hidden window) and write PNGs into outDir.
 * Filenames: timer.png, sessions.png, settings.png, about.png, timer-running.png
 */
int dumpDesktopScreenshots(AppController& app, const char* outDir);

} // namespace helix

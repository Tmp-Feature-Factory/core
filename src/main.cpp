#include "helix/app_controller.hpp"
#include "helix/http_api.hpp"

#if defined(HELIX_HAS_GUI)
#  include "helix/desktop_app.hpp"
#endif

#include <chrono>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <string>
#include <thread>

namespace {

struct Options {
  bool headless = false;
  bool enableApi = false;
  int port = 7420;
  std::string title = "Helix Focus Timer";
  std::string dumpScreenshotsDir;
};

void printHelp() {
  std::cout
      << "Helix Focus Timer v" << HELIX_VERSION << "\n"
      << "Native desktop focus timer for macOS, Windows, and Linux.\n\n"
      << "Usage: helix [options]\n"
      << "  (default)         Open the desktop app window\n"
      << "  --api             Enable local automation port (for desktop e2e)\n"
      << "  --port <n>        Automation port (default 7420; implies --api)\n"
      << "  --headless        No window; keep process alive for automation\n"
      << "  --dump-screenshots <dir>\n"
      << "                    Render product screens to PNGs and exit\n"
      << "  --title <text>    Window title\n"
      << "  --help            Show this help\n";
}

Options parseArgs(int argc, char** argv) {
  Options opts;
  for (int i = 1; i < argc; ++i) {
    const std::string arg = argv[i];
    if (arg == "--help" || arg == "-h") {
      printHelp();
      std::exit(0);
    }
    if (arg == "--headless") {
      opts.headless = true;
      continue;
    }
    if (arg == "--api") {
      opts.enableApi = true;
      continue;
    }
    if (arg == "--port" && i + 1 < argc) {
      opts.port = std::atoi(argv[++i]);
      opts.enableApi = true;
      continue;
    }
    if (arg == "--dump-screenshots" && i + 1 < argc) {
      opts.dumpScreenshotsDir = argv[++i];
      continue;
    }
    if (arg == "--title" && i + 1 < argc) {
      opts.title = argv[++i];
      continue;
    }
    std::cerr << "Unknown argument: " << arg << "\n";
    printHelp();
    std::exit(2);
  }
  return opts;
}

} // namespace

int main(int argc, char** argv) {
  const Options opts = parseArgs(argc, argv);
  helix::AppController app;

  std::unique_ptr<helix::HttpApiServer> api;
  if (opts.enableApi) {
    api = std::make_unique<helix::HttpApiServer>(app, opts.port);
    if (!api->start()) {
      std::cerr << "helix: failed to bind automation port " << opts.port << "\n";
      return 1;
    }
    std::cout << "helix: desktop automation on http://127.0.0.1:" << opts.port << "\n";
  }

  if (opts.headless) {
    if (!opts.enableApi) {
      std::cerr << "helix: --headless requires --api (or --port)\n";
      return 2;
    }
    std::cout << "helix: headless desktop process (screens driven via automation API)\n";
    while (true) {
      app.tick(1);
      app.takeAlerts(); // nobody to alert; keep the queue from growing
      std::this_thread::sleep_for(std::chrono::seconds(1));
    }
  }

#if defined(HELIX_HAS_GUI)
  if (!opts.dumpScreenshotsDir.empty()) {
    return helix::dumpDesktopScreenshots(app, opts.dumpScreenshotsDir.c_str());
  }
  return helix::runDesktopApp(app, opts.title.c_str());
#else
  if (!opts.dumpScreenshotsDir.empty()) {
    std::cerr << "helix: --dump-screenshots requires a GUI build (-DHELIX_BUILD_GUI=ON)\n";
    return 1;
  }
  std::cerr << "helix: this build has no desktop GUI; rebuild with -DHELIX_BUILD_GUI=ON\n";
  return 1;
#endif
}

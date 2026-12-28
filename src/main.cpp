#include "helix/app_controller.hpp"
#include "helix/data_files.hpp"
#include "helix/http_api.hpp"

#if defined(HELIX_HAS_GUI)
#  include "helix/desktop_app.hpp"
#endif

#if defined(_WIN32)
#  define WIN32_LEAN_AND_MEAN
#  define NOMINMAX
#  include <windows.h>
#  include <shellapi.h>
#endif

#include <chrono>
#include <cstdlib>
#include <filesystem>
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
  std::filesystem::path dataDir;
};

/** Argument as a path. On Windows, argv loses characters outside the system code page. */
std::filesystem::path pathArg(int index, char** argv) {
#if defined(_WIN32)
  int count = 0;
  if (wchar_t** wide = CommandLineToArgvW(GetCommandLineW(), &count)) {
    const std::filesystem::path path = index < count ? std::filesystem::path(wide[index]) : std::filesystem::path();
    LocalFree(wide);
    return path;
  }
#endif
  return std::filesystem::path(argv[index]);
}

void printHelp() {
  std::cout
      << "Helix Focus Timer v" << HELIX_VERSION << "\n"
      << "Native desktop focus timer for macOS, Windows, and Linux.\n\n"
      << "Usage: helix [options]\n"
      << "  (default)         Open the desktop app window\n"
      << "  --api             Enable local automation port (for desktop e2e)\n"
      << "  --port <n>        Automation port (default 7420; implies --api)\n"
      << "  --headless        No window; keep process alive for automation\n"
      << "  --data-dir <dir>  Where to save history and settings\n"
      << "                    (default: your user data folder; --headless saves nothing by default)\n"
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
    if (arg == "--data-dir" && i + 1 < argc) {
      opts.dataDir = pathArg(++i, argv);
      if (opts.dataDir.empty()) {
        std::cerr << "helix: --data-dir needs a folder\n";
        std::exit(2);
      }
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
  const bool dumpScreenshots = !opts.dumpScreenshotsDir.empty();
  const auto dataDir = helix::resolveDataDir(opts.dataDir, opts.headless, dumpScreenshots);
  if (dataDir.empty() && !opts.headless && !dumpScreenshots) {
    std::cerr << "helix: warning: no user data folder found; history and settings won't be saved\n";
  }
  helix::AppController app(dataDir);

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

#include "helix/app_controller.hpp"
#include "helix/http_api.hpp"

#if defined(HELIX_HAS_GUI)
#  include "helix/desktop_app.hpp"
#endif

#include <chrono>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <memory>
#include <string>
#include <thread>

namespace {

struct Options {
  bool headless = false;
  bool gui = true;
  int port = 7420;
  std::string title = "Helix Focus Timer";
};

void printHelp() {
  std::cout
      << "Helix Focus Timer v" << HELIX_VERSION << "\n"
      << "Usage: helix [options]\n"
      << "  --headless       Run without GUI (HTTP API only)\n"
      << "  --port <n>       HTTP control port (default 7420)\n"
      << "  --no-api         Do not start the HTTP control API\n"
      << "  --title <text>   Window title\n"
      << "  --help           Show this help\n";
}

Options parseArgs(int argc, char** argv) {
  Options opts;
  bool api = true;
  for (int i = 1; i < argc; ++i) {
    const std::string arg = argv[i];
    if (arg == "--help" || arg == "-h") {
      printHelp();
      std::exit(0);
    }
    if (arg == "--headless") {
      opts.headless = true;
      opts.gui = false;
      continue;
    }
    if (arg == "--no-api") {
      api = false;
      continue;
    }
    if (arg == "--port" && i + 1 < argc) {
      opts.port = std::atoi(argv[++i]);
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
  if (!api) {
    opts.port = -1;
  }
  return opts;
}

} // namespace

int main(int argc, char** argv) {
  const Options opts = parseArgs(argc, argv);
  helix::AppController app;

  std::unique_ptr<helix::HttpApiServer> api;
  if (opts.port > 0) {
    api = std::make_unique<helix::HttpApiServer>(app, opts.port);
    if (!api->start()) {
      std::cerr << "helix: failed to bind HTTP API on port " << opts.port << "\n";
      return 1;
    }
    std::cout << "helix: API listening on http://127.0.0.1:" << opts.port << "\n";
  }

  if (opts.headless || !opts.gui) {
    std::cout << "helix: headless mode — POST /api/action to drive screens\n";
    while (true) {
      app.tick(1);
      std::this_thread::sleep_for(std::chrono::seconds(1));
    }
  }

#if defined(HELIX_HAS_GUI)
  return helix::runDesktopApp(app, opts.title.c_str());
#else
  std::cerr << "helix: GUI was not built; use --headless\n";
  return 1;
#endif
}

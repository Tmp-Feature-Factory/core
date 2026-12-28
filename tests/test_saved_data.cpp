#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include "helix/app_controller.hpp"
#include "helix/data_files.hpp"

#include <atomic>
#include <chrono>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <iterator>
#include <random>
#include <sstream>
#include <string>
#include <thread>

namespace fs = std::filesystem;
using helix::AppController;
using helix::ScreenId;

namespace {

/** Unique folder per test, because CTest runs each case in its own process. */
struct TempDir {
  fs::path path;
  TempDir() {
    std::random_device random;
    path = fs::temp_directory_path() / ("helix-test-" + std::to_string(random()) + "-" + std::to_string(random()));
    fs::create_directories(path);
  }
  ~TempDir() {
    std::error_code ec;
    fs::remove_all(path, ec);
  }
  fs::path settings() const { return path / "settings.txt"; }
  fs::path sessions() const { return path / "sessions.tsv"; }
};

std::string read(const fs::path& file) {
  std::ifstream in(file, std::ios::binary);
  return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

void write(const fs::path& file, const std::string& content) {
  std::ofstream(file, std::ios::binary) << content;
}

/** Collects warnings while in scope. */
struct Warnings {
  std::ostringstream text;
  std::streambuf* previous = std::cerr.rdbuf(text.rdbuf());
  ~Warnings() { std::cerr.rdbuf(previous); }
  bool mention(const std::string& what) const { return text.str().find(what) != std::string::npos; }
};

void completeFocus(AppController& app) {
  app.performAction(ScreenId::Timer, "start");
  app.tick(app.timer().snapshot().totalSeconds);
}

void requireSameSessions(const AppController& a, const AppController& b) {
  REQUIRE(a.sessions().size() == b.sessions().size());
  REQUIRE(a.sessions().totalFocusSeconds() == b.sessions().totalFocusSeconds());
  for (std::size_t i = 0; i < a.sessions().size(); ++i) {
    const auto& x = a.sessions().all()[i];
    const auto& y = b.sessions().all()[i];
    REQUIRE(x.id == y.id);
    REQUIRE(x.startedAt == y.startedAt);
    REQUIRE(x.focusSeconds == y.focusSeconds);
    REQUIRE(x.completed == y.completed);
    REQUIRE(x.label == y.label);
  }
}

void setEnv(const char* name, const std::string& value) {
#if defined(_WIN32)
  _putenv_s(name, value.c_str());
#else
  setenv(name, value.c_str(), 1);
#endif
}

const std::string kGoodRow = "sess-3\t2026-12-28T09:30:00Z\t1500\ttrue\tFocus complete\n";

} // namespace

TEST_CASE("Each settings change is saved at once", "[saved][1.AC1][1.AC2]") {
  TempDir dir;
  AppController app(dir.path); // stays open: nothing depends on a clean exit
  const auto reloaded = [&] { return AppController(dir.path).settings().get(); };

  REQUIRE(app.performAction(ScreenId::Settings, "focus_plus"));
  REQUIRE(reloaded().focusMinutes == 26);
  REQUIRE(app.performAction(ScreenId::Settings, "break_minus"));
  REQUIRE(reloaded().breakMinutes == 4);
  REQUIRE(app.performAction(ScreenId::Settings, "theme_moss"));
  REQUIRE(reloaded().theme == "moss");
  REQUIRE(app.performAction(ScreenId::Settings, "toggle_sound"));
  REQUIRE_FALSE(reloaded().soundEnabled);
  REQUIRE(reloaded().focusMinutes == 26);

  AppController restarted(dir.path);
  restarted.performAction(ScreenId::Timer, "start");
  REQUIRE(restarted.timer().snapshot().totalSeconds == 26 * 60);
}

TEST_CASE("Out-of-range settings are clamped without a backup", "[saved][1.AC3]") {
  TempDir dir;
  write(dir.settings(), "version=1\nfocusMinutes=999999999999999999999\nbreakMinutes=-3\nsoundEnabled=false\ntheme=frost\n");
  const auto s = AppController(dir.path).settings().get();
  REQUIRE(s.focusMinutes == 120);
  REQUIRE(s.breakMinutes == 1);
  REQUIRE_FALSE(s.soundEnabled);
  REQUIRE(s.theme == "frost");
  REQUIRE_FALSE(fs::exists(dir.path / "settings.txt.bak"));
}

TEST_CASE("Unreadable settings use defaults and keep the others", "[saved][1.AC3]") {
  TempDir dir;
  const std::string original = "version=1\nfocusMinutes=25x\nbreakMinutes=9\nsoundEnabled=maybe\ntheme=frost\n";
  write(dir.settings(), original);
  const auto s = AppController(dir.path).settings().get();
  REQUIRE(s.focusMinutes == 25);
  REQUIRE(s.breakMinutes == 9);
  REQUIRE(s.soundEnabled);
  REQUIRE(s.theme == "frost");
  REQUIRE(read(dir.path / "settings.txt.bak") == original);
}

TEST_CASE("Files edited on Windows load normally", "[saved][1.AC3]") {
  TempDir dir;
  write(dir.settings(), "\xEF\xBB\xBFversion=1\r\nfocusMinutes=30\r\nbreakMinutes=9\r\nsoundEnabled=true\r\ntheme=frost\r\n");
  const auto s = AppController(dir.path).settings().get();
  REQUIRE(s.focusMinutes == 30);
  REQUIRE(s.theme == "frost");
  REQUIRE_FALSE(fs::exists(dir.path / "settings.txt.bak"));
}

TEST_CASE("Completed and skipped sessions survive a restart", "[saved][2.AC1][3.AC2]") {
  TempDir dir;
  AppController app(dir.path);
  completeFocus(app);
  app.performAction(ScreenId::Timer, "start");
  app.tick(30);
  app.performAction(ScreenId::Timer, "skip");

  AppController restarted(dir.path);
  requireSameSessions(app, restarted);
  REQUIRE(restarted.sessions().size() == 2);
  REQUIRE_FALSE(restarted.sessions().all()[0].completed);
  REQUIRE(restarted.sessions().all()[0].focusSeconds == 30);
  REQUIRE(restarted.sessions().all()[1].completed);
  REQUIRE(restarted.sessions().totalFocusSeconds() == 25 * 60 + 30);
}

TEST_CASE("Special characters in labels survive and stay valid JSON", "[saved][2.AC1]") {
  TempDir dir;
  AppController app;
  app.sessions().add(60, true, "tab\t line\n return\r back\\slash \"quote\" caf\xC3\xA9");
  REQUIRE(app.sessions().save(dir.sessions()));
  AppController restarted(dir.path);
  requireSameSessions(app, restarted);
  REQUIRE(restarted.jsonState().find("tab\\u0009 line\\u000a return\\u000d back\\\\slash \\\"quote\\\"") != std::string::npos);
}

TEST_CASE("New session IDs never repeat a saved one", "[saved][2.AC2]") {
  TempDir dir;
  const auto nextId = [&] {
    AppController app(dir.path);
    completeFocus(app);
    return app.sessions().all().front().id;
  };
  REQUIRE(nextId() == "sess-1");
  REQUIRE(nextId() == "sess-2");
  AppController(dir.path).performAction(ScreenId::Sessions, "clear");
  REQUIRE(nextId() == "sess-3");

  write(dir.sessions(), "version\t1\nnextId\t2\n" + kGoodRow);
  REQUIRE(nextId() == "sess-4");
  write(dir.sessions(), "version\t1\nnextId\t2\nsess-9\tbroken\n");
  REQUIRE(nextId() == "sess-10");
}

TEST_CASE("Clear history is permanent", "[saved][2.AC3]") {
  TempDir dir;
  AppController app(dir.path);
  completeFocus(app);
  REQUIRE(AppController(dir.path).sessions().size() == 1);
  app.performAction(ScreenId::Sessions, "clear");
  AppController restarted(dir.path);
  REQUIRE(restarted.sessions().size() == 0);
  REQUIRE(restarted.sessions().totalFocusSeconds() == 0);
}

TEST_CASE("startedAt is when the focus block started", "[saved][3.AC1]") {
  const bool paused = GENERATE_COPY(false, true);
  AppController app;
  app.performAction(ScreenId::Timer, "start");
  const auto noted = helix::SessionStore::nowIso8601();
  if (paused) app.performAction(ScreenId::Timer, "pause");
  std::this_thread::sleep_for(std::chrono::milliseconds(2100));
  if (paused) app.performAction(ScreenId::Timer, "resume");
  app.tick(25 * 60);
  REQUIRE(app.sessions().size() == 1);
  REQUIRE(app.sessions().all().front().startedAt <= noted);
}

TEST_CASE("Changing durations while paused keeps the block type", "[saved][3.AC3]") {
  const bool skip = GENERATE_COPY(false, true);
  AppController app;
  const auto finish = [&] {
    if (skip) {
      app.performAction(ScreenId::Timer, "skip");
    } else {
      app.performAction(ScreenId::Timer, "resume");
      app.tick(app.timer().snapshot().remainingSeconds);
    }
  };

  SECTION("a focus block is recorded once") {
    app.performAction(ScreenId::Timer, "start");
    app.tick(10);
    app.performAction(ScreenId::Timer, "pause");
    app.performAction(ScreenId::Settings, "focus_plus");
    finish();
    REQUIRE(app.sessions().size() == 1);
    REQUIRE(app.sessions().all().front().completed == !skip);
    REQUIRE(app.timer().completedFocusCount() == 1);
  }
  SECTION("a break as long as a focus block is not recorded") {
    app.settings().setFocusMinutes(5);
    app.timer().applySettings(app.settings().get());
    app.performAction(ScreenId::Timer, "start_break");
    app.performAction(ScreenId::Timer, "pause");
    finish();
    REQUIRE(app.sessions().size() == 0);
    REQUIRE(app.timer().completedFocusCount() == 0);
  }
}

TEST_CASE("Starting without saved files uses defaults and creates nothing", "[saved][4.AC1]") {
  TempDir dir;
  const auto missing = dir.path / "not" / "there";
  AppController app(missing);
  REQUIRE(app.settings().get().focusMinutes == 25);
  REQUIRE(app.settings().get().theme == "ember");
  REQUIRE(app.sessions().size() == 0);
  REQUIRE_FALSE(fs::exists(dir.path / "not"));
  completeFocus(app);
  REQUIRE(AppController(missing).sessions().size() == 1);
}

TEST_CASE("A damaged history keeps readable rows and is backed up", "[saved][4.AC2]") {
  TempDir dir;
  const std::string bad = GENERATE(as<std::string>{},
      "garbage\n",
      "sess-2\t2026-12-28T09:00:00Z\t7201\ttrue\ttoo long\n",
      "sess-2\t2026-12-28T09:00:00Z\t10\tyes\tbad flag\n",
      "sess-2\tyesterday\t10\ttrue\tbad time\n",
      "sess-2\t2026-12-28T09:00:00Z\t10\ttrue\tbad escape \\x\n",
      "sess-3\t2026-12-28T09:00:00Z\t10\ttrue\tduplicate\n",
      "sess-2\t2026-12-28T09:00:00Z\t10");
  const std::string original = "version\t1\nnextId\t4\n" + kGoodRow + bad;
  write(dir.sessions(), original);
  AppController app(dir.path);
  REQUIRE(app.sessions().size() == 1);
  REQUIRE(app.sessions().all().front().id == "sess-3");
  REQUIRE(read(dir.path / "sessions.tsv.bak") == original);
  completeFocus(app);
  REQUIRE(AppController(dir.path).sessions().size() == 2);
}

TEST_CASE("Damaged headers are backed up", "[saved][4.AC2]") {
  TempDir dir;
  const std::string history = GENERATE(as<std::string>{}, "nextId\t4\n" + kGoodRow, "version\tx\nnextId\t4\n" + kGoodRow,
                                       "version\t1\n" + kGoodRow);
  write(dir.sessions(), history);
  write(dir.settings(), "version=1\n");
  REQUIRE(AppController(dir.path).sessions().size() == 1);
  REQUIRE(read(dir.path / "sessions.tsv.bak") == history);
  REQUIRE(read(dir.path / "settings.txt.bak") == "version=1\n");
}

TEST_CASE("An existing backup is never overwritten", "[saved][4.AC2]") {
  TempDir dir;
  write(dir.path / "sessions.tsv.bak", "older backup");
  write(dir.sessions(), "damaged");
  AppController first(dir.path);
  AppController again(dir.path); // same content: no second copy
  REQUIRE(read(dir.path / "sessions.tsv.bak") == "older backup");
  REQUIRE(read(dir.path / "sessions.tsv.bak.1") == "damaged");
  REQUIRE_FALSE(fs::exists(dir.path / "sessions.tsv.bak.2"));
}

TEST_CASE("An empty file is treated as no data", "[saved][4.AC2]") {
  TempDir dir;
  write(dir.sessions(), "");
  AppController app(dir.path);
  REQUIRE_FALSE(fs::exists(dir.path / "sessions.tsv.bak"));
  completeFocus(app);
  REQUIRE(AppController(dir.path).sessions().size() == 1);
}

TEST_CASE("A failed save keeps the old file and the app running", "[saved][4.AC3]") {
  TempDir dir;
  AppController app(dir.path);
  app.performAction(ScreenId::Settings, "focus_plus");
  const auto before = read(dir.settings());
  fs::create_directories(dir.path / "settings.txt.tmp" / "blocker");
  Warnings warnings;
  REQUIRE(app.performAction(ScreenId::Settings, "focus_plus"));
  REQUIRE(app.settings().get().focusMinutes == 27);
  REQUIRE(warnings.mention("settings.txt"));
  REQUIRE(read(dir.settings()) == before);
  fs::remove_all(dir.path / "settings.txt.tmp");
  REQUIRE(app.performAction(ScreenId::Settings, "theme_moss"));
  REQUIRE(AppController(dir.path).settings().get().focusMinutes == 27);
}

TEST_CASE("A data folder that can't be created does not stop the app", "[saved][4.AC3]") {
  TempDir dir;
  write(dir.path / "file", "x");
  Warnings warnings;
  AppController app(dir.path / "file" / "data");
  REQUIRE(app.performAction(ScreenId::Settings, "focus_plus"));
  completeFocus(app);
  REQUIRE(app.sessions().size() == 1);
  REQUIRE(warnings.mention("settings.txt"));
  REQUIRE(warnings.mention("sessions.tsv"));
}

#if !defined(_WIN32) // creating links needs extra rights on Windows
TEST_CASE("Linked files are written through, not replaced", "[saved][2.AC1]") {
  TempDir dir;
  TempDir elsewhere;
  fs::create_symlink(elsewhere.settings(), dir.settings());

  Warnings warnings;
  AppController missingTarget(dir.path);
  missingTarget.performAction(ScreenId::Settings, "focus_plus");
  REQUIRE(warnings.mention("settings.txt"));
  REQUIRE(fs::is_symlink(dir.settings()));

  write(elsewhere.settings(), "version=1\nfocusMinutes=30\nbreakMinutes=5\nsoundEnabled=true\ntheme=ember\n");
  AppController app(dir.path);
  app.performAction(ScreenId::Settings, "focus_plus");
  REQUIRE(fs::is_symlink(dir.settings()));
  REQUIRE(read(elsewhere.settings()).find("focusMinutes=31") != std::string::npos);
}
#endif

TEST_CASE("The data folder depends on how Helix runs", "[saved][4.AC4][4.AC5]") {
  TempDir home;
  setEnv("HOME", home.path.string());
  setEnv("APPDATA", home.path.string());
  setEnv("XDG_DATA_HOME", "relative"); // ignored
#if defined(_WIN32)
  const auto expected = home.path / "Helix";
#elif defined(__APPLE__)
  const auto expected = home.path / "Library" / "Application Support" / "Helix";
#else
  const auto expected = home.path / ".local" / "share" / "helix";
#endif
  REQUIRE(helix::resolveDataDir({}, false, false) == expected);
  REQUIRE(helix::resolveDataDir({}, true, false).empty());
  REQUIRE(helix::resolveDataDir({}, false, true).empty());
  REQUIRE(helix::resolveDataDir(home.path, true, false) == home.path);
  REQUIRE(helix::resolveDataDir(home.path, false, true).empty());
  REQUIRE(helix::resolveDataDir("data", true, false) == fs::current_path() / "data");

#if !defined(_WIN32) && !defined(__APPLE__)
  setEnv("XDG_DATA_HOME", (home.path / "xdg").string());
  REQUIRE(helix::defaultDataDir() == home.path / "xdg" / "helix");
  setEnv("XDG_DATA_HOME", "relative");
#endif

  for (const std::string value : {"", "relative"}) {
    setEnv("HOME", value);
    setEnv("APPDATA", value);
    REQUIRE(helix::defaultDataDir().empty());
  }
}

TEST_CASE("Folders with accents work", "[saved][4.AC4]") {
  TempDir dir;
  const auto folder = dir.path / fs::u8path("donn\xC3\xA9" "es \xE6\x97\xA5");
  AppController app(folder);
  completeFocus(app);
  REQUIRE(AppController(folder).sessions().size() == 1);
}

TEST_CASE("Files that can't be replaced safely are never written", "[saved][4.AC6]") {
  TempDir dir;
  Warnings warnings;
  const auto useApp = [&] {
    AppController app(dir.path);
    REQUIRE(app.performAction(ScreenId::Settings, "focus_plus"));
    completeFocus(app);
    REQUIRE(app.performAction(ScreenId::Sessions, "clear"));
    return app.settings().get().focusMinutes;
  };

  SECTION("newer version") {
    const std::string settings = "version=2\nfocusMinutes=40\nnew=1\n";
    const std::string sessions = "version\t99999999999\nfuture\n";
    write(dir.settings(), settings);
    write(dir.sessions(), sessions);
    REQUIRE(useApp() == 26);
    REQUIRE(read(dir.settings()) == settings);
    REQUIRE(read(dir.sessions()) == sessions);
    REQUIRE_FALSE(fs::exists(dir.path / "sessions.tsv.bak"));
  }
  SECTION("unreadable") { // a folder can't be read as a file on any system, even as root
    fs::create_directory(dir.settings());
    fs::create_directory(dir.sessions());
    useApp();
    REQUIRE(fs::is_directory(dir.settings()));
    REQUIRE(fs::is_directory(dir.sessions()));
  }
  SECTION("damaged with no way to back it up") {
    const std::string original = "version\t1\nnextId\t4\n" + kGoodRow + "garbage\n";
    write(dir.sessions(), original);
    fs::create_directory(dir.path / "sessions.tsv.bak");
    for (int i = 1; i < 100; ++i) fs::create_directory(dir.path / ("sessions.tsv.bak." + std::to_string(i)));
    REQUIRE(AppController(dir.path).sessions().size() == 1);
    useApp();
    REQUIRE(read(dir.sessions()) == original);
  }
#if defined(__linux__)
  SECTION("opens but fails while being read") {
    fs::create_symlink("/proc/self/mem", dir.sessions());
    useApp();
    REQUIRE(fs::is_symlink(dir.sessions()));
  }
#endif
  REQUIRE(warnings.mention("sessions.tsv"));
  REQUIRE(warnings.mention("won't be saved during this run"));
}

TEST_CASE("State can be read while another thread changes it", "[saved][threads]") {
  AppController app;
  std::atomic<bool> done{false};
  std::thread writer([&] {
    for (int i = 0; i < 300; ++i) {
      completeFocus(app);
      if (i % 50 == 0) app.performAction(ScreenId::Sessions, "clear");
    }
    done = true;
  });
  std::size_t bytes = 0;
  while (!done) bytes += app.jsonState().size();
  writer.join();
  REQUIRE(bytes > 0);
  REQUIRE(app.sessions().size() == 49);
}

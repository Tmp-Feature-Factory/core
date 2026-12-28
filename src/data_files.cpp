#include "helix/data_files.hpp"

#include <cstdlib>
#include <fstream>
#include <iostream>
#include <limits>
#include <system_error>

#if defined(_WIN32)
#  include <chrono>
#  include <thread>
#endif

namespace fs = std::filesystem;

namespace helix {

namespace {

constexpr int kVersion = 1;
constexpr int kMaxBackups = 100;

enum class ReadResult { Ok, Missing, Unreadable };

void warn(const fs::path& file, const std::string& message) {
  std::cerr << "helix: warning: " << file.u8string() << ": " << message << "\n";
}

ReadResult readAll(const fs::path& file, std::string& out) {
  std::error_code ec;
  const auto status = fs::status(file, ec);
  if (status.type() == fs::file_type::not_found) return ReadResult::Missing;
  if (ec || !fs::is_regular_file(status)) return ReadResult::Unreadable;
  std::ifstream in(file, std::ios::binary);
  if (!in) return ReadResult::Unreadable;
  // Check the size as well as the stream: some standard libraries report a failed read as end of file.
  const auto size = fs::file_size(file, ec);
  if (ec) return ReadResult::Unreadable;
  out.resize(static_cast<std::size_t>(size));
  in.read(out.data(), static_cast<std::streamsize>(size));
  const bool complete = in && in.peek() == std::ifstream::traits_type::eof() && !in.bad();
  if (!complete) out.clear();
  return complete ? ReadResult::Ok : ReadResult::Unreadable;
}

bool replaceFile(const fs::path& from, const fs::path& to) {
  std::error_code ec;
  fs::rename(from, to, ec);
#if defined(_WIN32)
  // Antivirus and indexers can hold a file open for a moment.
  for (int i = 0; ec && i < 5; ++i) {
    std::this_thread::sleep_for(std::chrono::milliseconds(20));
    fs::rename(from, to, ec);
  }
#endif
  return !ec;
}

/** Copy the content to the first free backup name; an identical backup is reused. */
bool backup(const fs::path& file, const std::string& content) {
  for (int i = 0; i < kMaxBackups; ++i) {
    fs::path target = file;
    target += i == 0 ? ".bak" : ".bak." + std::to_string(i);
    std::string existing;
    const auto result = readAll(target, existing);
    if (result == ReadResult::Missing) return writeDataFile(target, content);
    if (result == ReadResult::Ok && existing == content) return true;
  }
  return false;
}

} // namespace

bool parseInt(const std::string& text, int& out) {
  const bool negative = !text.empty() && text[0] == '-';
  const std::size_t start = negative ? 1 : 0;
  if (text.size() == start) return false;
  constexpr long long limit = std::numeric_limits<int>::max();
  long long value = 0;
  for (std::size_t i = start; i < text.size(); ++i) {
    if (text[i] < '0' || text[i] > '9') return false;
    value = value * 10 + (text[i] - '0');
    if (value > limit) value = limit;
  }
  out = static_cast<int>(negative ? -value : value);
  return true;
}

DataFile readDataFile(const fs::path& file, char separator) {
  DataFile data;
  const auto result = readAll(file, data.content);
  if (result == ReadResult::Missing) return data;
  if (result == ReadResult::Unreadable) {
    warn(file, "can't be read; changes to it won't be saved during this run");
    data.canSave = false;
    return data;
  }
  if (data.content.empty()) {
    warn(file, "is empty; using defaults");
    return data;
  }

  // Tolerate a byte order mark and CRLF from text editors.
  std::size_t pos = data.content.rfind("\xEF\xBB\xBF", 0) == 0 ? 3 : 0;
  while (pos < data.content.size()) {
    auto end = data.content.find('\n', pos);
    if (end == std::string::npos) {
      data.damaged = true; // cut short
      end = data.content.size();
    }
    std::string line = data.content.substr(pos, end - pos);
    if (!line.empty() && line.back() == '\r') line.pop_back();
    if (!line.empty()) data.lines.push_back(std::move(line));
    pos = end + 1;
  }

  const std::string prefix = std::string("version") + separator;
  int version = 0;
  if (!data.lines.empty() && data.lines.front().rfind(prefix, 0) == 0) {
    if (!parseInt(data.lines.front().substr(prefix.size()), version)) version = 0;
    data.lines.erase(data.lines.begin());
  }
  if (version > kVersion) {
    warn(file, "was saved by a newer version of Helix; changes to it won't be saved during this run");
    data.lines.clear();
    data.damaged = false;
    data.canSave = false;
  } else if (version != kVersion) {
    data.damaged = true;
  }
  return data;
}

bool finishLoading(const fs::path& file, const DataFile& data) {
  if (!data.damaged) return data.canSave;
  if (!backup(file, data.content)) {
    warn(file, "is damaged and can't be backed up; changes to it won't be saved during this run");
    return false;
  }
  warn(file, "is damaged; readable data was kept and the original was backed up");
  return data.canSave;
}

bool writeDataFile(const fs::path& file, const std::string& content) {
  std::error_code ec;
  fs::create_directories(file.parent_path(), ec);
  // Write through a link instead of replacing it; fail if its target is missing.
  const bool isLink = fs::is_symlink(fs::symlink_status(file, ec));
  const fs::path target = isLink ? fs::canonical(file, ec) : file;
  if (isLink && ec) return false;
  fs::path temp = target;
  temp += ".tmp";
  std::ofstream out(temp, std::ios::binary | std::ios::trunc);
  if (!out) return false;
  out.write(content.data(), static_cast<std::streamsize>(content.size()));
  out.close();
  if (out && replaceFile(temp, target)) return true;
  fs::remove(temp, ec);
  return false;
}

fs::path defaultDataDir() {
#if defined(_WIN32)
  const wchar_t* appData = _wgetenv(L"APPDATA");
  const fs::path base = appData ? fs::path(appData) : fs::path();
  return base.is_absolute() ? base / "Helix" : fs::path();
#else
  const char* homeValue = std::getenv("HOME");
  const fs::path home = homeValue ? homeValue : "";
#  if defined(__APPLE__)
  return home.is_absolute() ? home / "Library" / "Application Support" / "Helix" : fs::path();
#  else
  const char* xdgValue = std::getenv("XDG_DATA_HOME");
  const fs::path xdg = xdgValue ? xdgValue : "";
  if (xdg.is_absolute()) return xdg / "helix";
  return home.is_absolute() ? home / ".local" / "share" / "helix" : fs::path();
#  endif
#endif
}

fs::path resolveDataDir(const fs::path& requested, bool headless, bool dumpScreenshots) {
  if (dumpScreenshots) return {};
  if (!requested.empty()) {
    // The window toolkit may change the working directory, so fix relative folders now.
    std::error_code ec;
    const auto full = fs::absolute(requested, ec);
    return ec ? requested : full;
  }
  return headless ? fs::path() : defaultDataDir();
}

} // namespace helix

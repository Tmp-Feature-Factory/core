#include "helix/session_store.hpp"

#include "helix/data_files.hpp"

#include <chrono>
#include <ctime>
#include <iomanip>
#include <set>
#include <sstream>

namespace helix {

namespace {

constexpr int kMaxSavedId = 1000000000;
constexpr int kMaxFocusSeconds = 120 * 60;

std::vector<std::string> splitTabs(const std::string& line) {
  std::vector<std::string> fields;
  std::size_t pos = 0;
  while (true) {
    const auto tab = line.find('\t', pos);
    fields.push_back(line.substr(pos, tab == std::string::npos ? tab : tab - pos));
    if (tab == std::string::npos) return fields;
    pos = tab + 1;
  }
}

std::string escapeLabel(const std::string& label) {
  std::string out;
  for (const char c : label) {
    if (c == '\\') out += "\\\\";
    else if (c == '\t') out += "\\t";
    else if (c == '\n') out += "\\n";
    else if (c == '\r') out += "\\r";
    else out += c;
  }
  return out;
}

bool unescapeLabel(const std::string& text, std::string& out) {
  out.clear();
  for (std::size_t i = 0; i < text.size(); ++i) {
    if (text[i] != '\\') {
      out += text[i];
      continue;
    }
    if (++i == text.size()) return false;
    if (text[i] == '\\') out += '\\';
    else if (text[i] == 't') out += '\t';
    else if (text[i] == 'n') out += '\n';
    else if (text[i] == 'r') out += '\r';
    else return false;
  }
  return true;
}

/** Number of a "sess-N" id, or 0 when it isn't one. */
int idNumber(const std::string& id) {
  int number = 0;
  if (id.rfind("sess-", 0) != 0 || !parseInt(id.substr(5), number)) return 0;
  return number >= 1 && number <= kMaxSavedId && id == "sess-" + std::to_string(number) ? number : 0;
}

bool isTimestamp(const std::string& text) {
  const std::string shape = "0000-00-00T00:00:00Z";
  if (text.size() != shape.size()) return false;
  for (std::size_t i = 0; i < shape.size(); ++i) {
    if (shape[i] == '0' ? (text[i] < '0' || text[i] > '9') : text[i] != shape[i]) return false;
  }
  return true;
}

bool parseRecord(const std::vector<std::string>& fields, SessionRecord& record) {
  if (fields.size() != 5 || idNumber(fields[0]) == 0 || !isTimestamp(fields[1])) return false;
  if (!parseInt(fields[2], record.focusSeconds)) return false;
  if (record.focusSeconds < 0 || record.focusSeconds > kMaxFocusSeconds) return false;
  if (fields[3] != "true" && fields[3] != "false") return false;
  record.id = fields[0];
  record.startedAt = fields[1];
  record.completed = fields[3] == "true";
  return unescapeLabel(fields[4], record.label);
}

} // namespace

std::string SessionStore::nowIso8601() {
  using clock = std::chrono::system_clock;
  const auto now = clock::now();
  const std::time_t t = clock::to_time_t(now);
  std::tm tm{};
#if defined(_WIN32)
  gmtime_s(&tm, &t);
#else
  gmtime_r(&t, &tm);
#endif
  std::ostringstream oss;
  oss << std::put_time(&tm, "%Y-%m-%dT%H:%M:%SZ");
  return oss.str();
}

SessionRecord SessionStore::add(int focusSeconds, bool completed, const std::string& label,
                                const std::string& startedAt) {
  SessionRecord record;
  record.id = "sess-" + std::to_string(nextId_++);
  record.startedAt = startedAt.empty() ? nowIso8601() : startedAt;
  record.focusSeconds = focusSeconds < 0 ? 0 : focusSeconds;
  record.completed = completed;
  record.label = label.empty() ? (completed ? "Focus complete" : "Focus interrupted") : label;
  sessions_.insert(sessions_.begin(), record);
  return record;
}

void SessionStore::clear() {
  sessions_.clear();
}

int SessionStore::totalFocusSeconds() const {
  int total = 0;
  for (const auto& s : sessions_) {
    total += s.focusSeconds;
  }
  return total;
}

bool SessionStore::load(const std::filesystem::path& file) {
  DataFile data = readDataFile(file, '\t');
  sessions_.clear();
  nextId_ = 1;
  bool foundNextId = false;
  std::set<std::string> ids;
  for (const auto& line : data.lines) {
    const auto fields = splitTabs(line);
    if (fields[0] == "nextId") {
      int saved = 0;
      if (foundNextId || fields.size() != 2 || !parseInt(fields[1], saved) || saved < 1 || saved > kMaxSavedId + 1) {
        data.damaged = true;
        continue;
      }
      foundNextId = true;
      if (saved > nextId_) nextId_ = saved;
      continue;
    }
    // Reserve the id even when the rest of the row is unusable.
    const int number = idNumber(fields[0]);
    if (number >= nextId_) nextId_ = number + 1;
    SessionRecord record;
    if (parseRecord(fields, record) && ids.insert(record.id).second) {
      sessions_.push_back(record);
    } else {
      data.damaged = true;
    }
  }
  if (!data.content.empty() && data.canSave && !foundNextId) data.damaged = true;
  return finishLoading(file, data);
}

bool SessionStore::save(const std::filesystem::path& file) const {
  std::ostringstream out;
  out << "version\t1\n"
      << "nextId\t" << nextId_ << "\n";
  for (const auto& s : sessions_) {
    out << s.id << '\t' << s.startedAt << '\t' << s.focusSeconds << '\t' << (s.completed ? "true" : "false") << '\t'
        << escapeLabel(s.label) << '\n';
  }
  return writeDataFile(file, out.str());
}

} // namespace helix

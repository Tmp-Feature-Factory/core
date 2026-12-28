#pragma once

#include <filesystem>
#include <string>
#include <vector>

namespace helix {

/** A saved text file: a "version" line followed by data lines. */
struct DataFile {
  std::string content;
  std::vector<std::string> lines; // data lines, without the version line or blank lines
  bool damaged = false;           // set by the reader, or by the caller when a line is unusable
  bool canSave = true;            // false when writing the file could destroy data
};

/** Read a data file. Warns on stderr and never throws; a missing file is simply empty. */
DataFile readDataFile(const std::filesystem::path& file, char separator);

/** Back up the original if it was damaged. Returns false when the file must not be written during this run. */
bool finishLoading(const std::filesystem::path& file, const DataFile& data);

/** Replace the file only once the new content is fully written. Returns false and keeps the old file on failure. */
bool writeDataFile(const std::filesystem::path& file, const std::string& content);

/** Parse a whole decimal integer. Values too large for int become the nearest int. */
bool parseInt(const std::string& text, int& out);

/** Per-user data folder, or empty when it can't be determined. */
std::filesystem::path defaultDataDir();

/** Folder to use for this run; empty means keep everything in memory. */
std::filesystem::path resolveDataDir(const std::filesystem::path& requested, bool headless, bool dumpScreenshots);

} // namespace helix

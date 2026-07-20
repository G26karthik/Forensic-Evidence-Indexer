#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <string>

namespace fei {

struct FileRecord {
  std::string path, name, extension, sha256, modified, metadata_changed, permissions, owner;
  std::uintmax_t size = 0;
  std::size_t depth = 0;
  bool hidden = false;
  bool hashed = false;
};

struct Summary {
  std::uint64_t files = 0, directories = 0, bytes = 0, warnings = 0;
  std::uint64_t duplicate_files = 0, duplicate_bytes = 0, peak_queue_depth = 0;
  double elapsed_seconds = 0.0, cpu_seconds = 0.0;
};

struct IndexOptions {
  std::filesystem::path root;
  std::filesystem::path output = "reports";
  std::size_t threads = 0;
};

}  // namespace fei

#pragma once

#include "fei/models.hpp"

#include <filesystem>
#include <fstream>
#include <mutex>
#include <string>

namespace fei {

class ReportWriter {
 public:
  explicit ReportWriter(const std::filesystem::path& output);
  void file(const FileRecord& record);
  void warning(const std::string& code, const std::string& path, const std::string& detail);
  void duplicate(const std::string& hash, std::uintmax_t size, const std::string& original, const std::string& copy);
  void finish(const Summary& summary);

 private:
  void require_healthy() const;
  std::ofstream json_, csv_, warnings_, duplicates_;
  std::mutex mutex_;
  bool first_ = true, finished_ = false;
};

}  // namespace fei

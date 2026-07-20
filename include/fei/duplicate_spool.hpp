#pragma once

#include <array>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <functional>
#include <mutex>
#include <string>

namespace fei {

class ReportWriter;
struct DuplicateTotals { std::uint64_t files = 0, bytes = 0; };

class DuplicateSpool {
 public:
  explicit DuplicateSpool(const std::filesystem::path& output);
  void add(const std::string& hash, std::uintmax_t size, const std::string& path);
  DuplicateTotals resolve(ReportWriter& report, const std::function<void(const std::string&, const std::string&)>& warning);

 private:
  static constexpr std::size_t kShards = 64;
  std::size_t shard_for(const std::string& hash) const;
  std::filesystem::path root_;
  std::array<std::ofstream, kShards> files_;
  std::array<std::mutex, kShards> mutexes_;
};

}  // namespace fei

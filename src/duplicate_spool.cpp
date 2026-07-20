#include "fei/duplicate_spool.hpp"

#include "fei/report_writer.hpp"

#include <iomanip>
#include <sstream>
#include <stdexcept>
#include <unordered_map>

namespace fei {
namespace {

std::string hex_encode(const std::string& value) {
  std::ostringstream output;
  for (unsigned char character : value) output << std::hex << std::setw(2) << std::setfill('0') << static_cast<unsigned>(character);
  return output.str();
}

std::string hex_decode(const std::string& value) {
  if (value.size() % 2 != 0) throw std::runtime_error("invalid path encoding in duplicate spool");
  std::string output;
  output.reserve(value.size() / 2);
  for (std::size_t index = 0; index < value.size(); index += 2) {
    unsigned number = 0;
    std::istringstream input(value.substr(index, 2));
    input >> std::hex >> number;
    if (input.fail()) throw std::runtime_error("invalid path encoding in duplicate spool");
    output.push_back(static_cast<char>(number));
  }
  return output;
}

}  // namespace

DuplicateSpool::DuplicateSpool(const std::filesystem::path& output) : root_(output / ".hash-spool") {
  std::error_code error;
  std::filesystem::remove_all(root_, error);  // Controlled temporary directory below the selected report output.
  std::filesystem::create_directories(root_);
  for (std::size_t index = 0; index < kShards; ++index) {
    files_[index].open(root_ / ("shard-" + std::to_string(index) + ".tsv"), std::ios::binary | std::ios::trunc);
    if (!files_[index]) throw std::runtime_error("cannot create duplicate-detection spool");
  }
}

std::size_t DuplicateSpool::shard_for(const std::string& hash) const {
  if (hash.size() < 2) throw std::runtime_error("invalid SHA-256 digest");
  return std::stoul(hash.substr(0, 2), nullptr, 16) % kShards;
}

void DuplicateSpool::add(const std::string& hash, std::uintmax_t size, const std::string& path) {
  const std::size_t shard = shard_for(hash);
  std::lock_guard<std::mutex> lock(mutexes_[shard]);
  files_[shard] << hash << '\t' << size << '\t' << hex_encode(path) << '\n';
  if (!files_[shard]) throw std::runtime_error("duplicate-detection spool write failed");
}

DuplicateTotals DuplicateSpool::resolve(ReportWriter& report, const std::function<void(const std::string&, const std::string&)>& warning) {
  for (auto& file : files_) file.close();
  DuplicateTotals totals;
  struct Canonical { std::uintmax_t size; std::string path; };
  for (std::size_t shard = 0; shard < kShards; ++shard) {
    std::ifstream input(root_ / ("shard-" + std::to_string(shard) + ".tsv"), std::ios::binary);
    if (!input) throw std::runtime_error("cannot read duplicate-detection spool");
    std::unordered_map<std::string, Canonical> canonical;
    std::string line;
    while (std::getline(input, line)) {
      const std::size_t first = line.find('\t'), second = line.find('\t', first == std::string::npos ? 0 : first + 1);
      if (first == std::string::npos || second == std::string::npos) { warning("spool_parse_failure", "malformed duplicate spool row"); continue; }
      try {
        const std::string hash = line.substr(0, first);
        const std::uintmax_t size = std::stoull(line.substr(first + 1, second - first - 1));
        const std::string path = hex_decode(line.substr(second + 1));
        const auto found = canonical.find(hash);
        if (found == canonical.end()) canonical.emplace(hash, Canonical{size, path});
        else if (found->second.size == size) { ++totals.files; totals.bytes += size; report.duplicate(hash, size, found->second.path, path); }
        else warning("sha256_size_mismatch", "same digest with differing sizes; record excluded from duplicate count");
      } catch (const std::exception& error) { warning("spool_parse_failure", error.what()); }
    }
  }
  std::error_code error;
  std::filesystem::remove_all(root_, error);
  if (error) warning("spool_cleanup_failure", error.message());
  return totals;
}

}  // namespace fei

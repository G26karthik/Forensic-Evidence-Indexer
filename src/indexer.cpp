#include "fei/indexer.hpp"

#include "fei/blocking_queue.hpp"
#include "fei/duplicate_spool.hpp"
#include "fei/hash_engine.hpp"
#include "fei/report_writer.hpp"
#ifndef _WIN32
#include "fei/posix_metadata.h"
#endif

#include <algorithm>
#include <atomic>
#include <chrono>
#include <ctime>
#include <exception>
#include <iomanip>
#include <mutex>
#include <sstream>
#include <stdexcept>
#include <thread>
#include <vector>

namespace fei {
namespace {

using Clock = std::chrono::steady_clock;

std::string iso_time(std::filesystem::file_time_type value) {
  const auto system_time = std::chrono::system_clock::now() + (value - std::filesystem::file_time_type::clock::now());
  const std::time_t raw = std::chrono::system_clock::to_time_t(system_time);
  std::tm tm{};
#ifdef _WIN32
  gmtime_s(&tm, &raw);
#else
  gmtime_r(&raw, &tm);
#endif
  std::ostringstream output;
  output << std::put_time(&tm, "%Y-%m-%dT%H:%M:%SZ");
  return output.str();
}

std::string iso_unix_time(long long value) {
  const std::time_t raw = static_cast<std::time_t>(value);
  std::tm tm{};
#ifdef _WIN32
  gmtime_s(&tm, &raw);
#else
  gmtime_r(&raw, &tm);
#endif
  std::ostringstream output;
  output << std::put_time(&tm, "%Y-%m-%dT%H:%M:%SZ");
  return output.str();
}

bool is_within(const std::filesystem::path& child, const std::filesystem::path& parent) {
  const std::filesystem::path relative = child.lexically_relative(parent);
  return relative == "." || (!relative.empty() && *relative.begin() != "..");
}

std::string permissions_for(const std::filesystem::path& path) {
  std::error_code error;
  const auto status = std::filesystem::status(path, error);
  if (error) return {};
  std::ostringstream output;
  output << std::oct << (static_cast<unsigned>(status.permissions()) & 0777);
  return output.str();
}

FileRecord build_record(const std::filesystem::path& path, const std::filesystem::path& root, const std::function<void(const std::string&, const std::string&, const std::string&)>& warning) {
  FileRecord record;
  std::error_code error;
  const std::filesystem::path absolute = std::filesystem::absolute(path, error);
  record.path = (error ? path : absolute).u8string();
  record.name = path.filename().u8string();
  record.extension = path.extension().u8string();
  record.hidden = !record.name.empty() && record.name.front() == '.';
  const std::filesystem::path relative = std::filesystem::relative(path, root, error);
  if (!error) record.depth = static_cast<std::size_t>(std::distance(relative.begin(), relative.end()));

  const auto size_before = std::filesystem::file_size(path, error);
  if (error) { warning("file_size_failure", record.path, error.message()); error.clear(); }
  else record.size = size_before;
  const auto modified_before = std::filesystem::last_write_time(path, error);
  if (error) { warning("mtime_failure", record.path, error.message()); error.clear(); }
  else record.modified = iso_time(modified_before);
  record.permissions = permissions_for(path);
#ifndef _WIN32
  fei_posix_metadata metadata{};
  if (fei_read_posix_metadata(path.c_str(), &metadata) == 0) {
    record.permissions = [&] { std::ostringstream output; output << std::oct << metadata.permissions; return output.str(); }();
    record.owner = metadata.owner;
    record.metadata_changed = iso_unix_time(metadata.metadata_changed_unix_seconds);
  } else warning("posix_metadata_failure", record.path, "stat/getpwuid failed");
#endif

  const HashResult hash = sha256_file(path);
  if (hash.digest.empty()) { warning("hash_failure", record.path, hash.error); return record; }
  const auto size_after = std::filesystem::file_size(path, error);
  const auto modified_after = std::filesystem::last_write_time(path, error);
  if (error || size_before != size_after || modified_before != modified_after) {
    warning("file_changed_during_hash", record.path, error ? error.message() : "size or modification time changed");
    return record;
  }
  record.sha256 = hash.digest;
  record.hashed = true;
  return record;
}

}  // namespace

Summary index(const IndexOptions& requested) {
  IndexOptions options = requested;
  if (options.threads == 0) options.threads = std::max(1u, std::min(8u, std::thread::hardware_concurrency()));
  if (options.threads > 256) throw std::runtime_error("thread count must be between 1 and 256");
  std::error_code error;
  if (!std::filesystem::is_directory(options.root, error) || error) throw std::runtime_error("scan root is not a readable directory: " + options.root.string());
  const std::filesystem::path root = std::filesystem::weakly_canonical(options.root, error).lexically_normal();
  if (error) throw std::runtime_error("cannot canonicalize scan root: " + error.message());
  const std::filesystem::path output = std::filesystem::absolute(options.output, error).lexically_normal();
  if (error || is_within(output, root)) throw std::runtime_error("report output must be outside the scan root");

  ReportWriter report(output);
  DuplicateSpool spool(output);
  BlockingQueue<std::filesystem::path> queue(std::max<std::size_t>(256, options.threads * 64));
  std::atomic<std::uint64_t> files{0}, directories{1}, bytes{0}, warnings{0};
  std::mutex warning_mutex, failure_mutex;
  std::exception_ptr failure;
  const auto capture_failure = [&] {
    std::lock_guard<std::mutex> lock(failure_mutex);
    if (!failure) failure = std::current_exception();
  };
  const auto warning = [&](const std::string& code, const std::string& path, const std::string& detail) {
    ++warnings;
    try {
      std::lock_guard<std::mutex> lock(warning_mutex);
      report.warning(code, path, detail);
    } catch (...) { capture_failure(); }
  };
  const auto started = Clock::now();
  const std::clock_t cpu_started = std::clock();
  std::vector<std::thread> workers;
  workers.reserve(options.threads);
  for (std::size_t worker = 0; worker < options.threads; ++worker) {
    workers.emplace_back([&] {
      while (const auto task = queue.pop()) {
        try {
          FileRecord record = build_record(*task, root, warning);
          bytes += record.size;
          ++files;
          report.file(record);
          if (record.hashed) spool.add(record.sha256, record.size, record.path);
        } catch (const std::exception& exception) { warning("worker_failure", task->u8string(), exception.what()); }
      }
    });
  }

  std::filesystem::recursive_directory_iterator iterator(root, std::filesystem::directory_options::skip_permission_denied, error), end;
  if (error) warning("enumeration_failure", root.u8string(), error.message());
  for (; iterator != end; iterator.increment(error)) {
    if (error) { warning("enumeration_failure", iterator->path().u8string(), error.message()); error.clear(); continue; }
    const auto link_status = iterator->symlink_status(error);
    if (error) { warning("status_failure", iterator->path().u8string(), error.message()); error.clear(); continue; }
    if (std::filesystem::is_symlink(link_status)) { warning("symlink_skipped", iterator->path().u8string(), "symbolic links are not indexed"); continue; }
    if (std::filesystem::is_directory(link_status)) { ++directories; continue; }
    if (std::filesystem::is_regular_file(link_status) && !queue.push(iterator->path())) break;
  }
  queue.close();
  for (auto& worker : workers) worker.join();
  if (failure) std::rethrow_exception(failure);
  const DuplicateTotals totals = spool.resolve(report, [&](const std::string& code, const std::string& detail) { warning(code, {}, detail); });
  Summary summary{files, directories, bytes, warnings, totals.files, totals.bytes, queue.peak_depth(),
                  std::chrono::duration<double>(Clock::now() - started).count(), static_cast<double>(std::clock() - cpu_started) / CLOCKS_PER_SEC};
  report.finish(summary);
  return summary;
}

}  // namespace fei

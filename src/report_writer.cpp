#include "fei/report_writer.hpp"

#include <iomanip>
#include <sstream>
#include <stdexcept>

namespace fei {
namespace {

std::string json_escape(const std::string& value) {
  std::ostringstream output;
  for (unsigned char character : value) {
    switch (character) {
      case '"': output << "\\\""; break; case '\\': output << "\\\\"; break; case '\b': output << "\\b"; break;
      case '\f': output << "\\f"; break; case '\n': output << "\\n"; break; case '\r': output << "\\r"; break; case '\t': output << "\\t"; break;
      default: if (character < 0x20) output << "\\u" << std::hex << std::setw(4) << std::setfill('0') << static_cast<int>(character) << std::dec; else output << character;
    }
  }
  return output.str();
}

std::string csv_escape(const std::string& value) {
  if (value.find_first_of(",\"\r\n") == std::string::npos) return value;
  std::string escaped = "\"";
  for (char character : value) escaped += character == '"' ? "\"\"" : std::string(1, character);
  return escaped + "\"";
}

}  // namespace

ReportWriter::ReportWriter(const std::filesystem::path& output) {
  std::filesystem::create_directories(output);
  json_.open(output / "report.json", std::ios::trunc);
  csv_.open(output / "report.csv", std::ios::trunc);
  warnings_.open(output / "warnings.csv", std::ios::trunc);
  duplicates_.open(output / "duplicates.csv", std::ios::trunc);
  require_healthy();
  json_ << "{\n  \"files\": [\n";
  csv_ << "path,name,extension,size,sha256,modified,metadata_changed,permissions,owner,depth,hidden,hash_status\n";
  warnings_ << "code,path,detail\n";
  duplicates_ << "sha256,size,original_path,duplicate_path\n";
}

void ReportWriter::file(const FileRecord& record) {
  std::lock_guard<std::mutex> lock(mutex_);
  json_ << (first_ ? "" : ",\n") << "    {\"path\":\"" << json_escape(record.path) << "\",\"name\":\"" << json_escape(record.name)
        << "\",\"extension\":\"" << json_escape(record.extension) << "\",\"size\":" << record.size << ",\"sha256\":\"" << record.sha256
        << "\",\"modified\":\"" << record.modified << "\",\"metadata_changed\":\"" << record.metadata_changed << "\",\"permissions\":\"" << record.permissions
        << "\",\"owner\":\"" << json_escape(record.owner) << "\",\"depth\":" << record.depth << ",\"hidden\":" << (record.hidden ? "true" : "false")
        << ",\"hash_status\":\"" << (record.hashed ? "ok" : "failed") << "\"}";
  csv_ << csv_escape(record.path) << ',' << csv_escape(record.name) << ',' << csv_escape(record.extension) << ',' << record.size << ',' << record.sha256 << ','
       << record.modified << ',' << record.metadata_changed << ',' << record.permissions << ',' << csv_escape(record.owner) << ',' << record.depth << ','
       << (record.hidden ? "true" : "false") << ',' << (record.hashed ? "ok" : "failed") << '\n';
  first_ = false;
  require_healthy();
}

void ReportWriter::warning(const std::string& code, const std::string& path, const std::string& detail) {
  std::lock_guard<std::mutex> lock(mutex_);
  warnings_ << csv_escape(code) << ',' << csv_escape(path) << ',' << csv_escape(detail) << '\n';
  require_healthy();
}

void ReportWriter::duplicate(const std::string& hash, std::uintmax_t size, const std::string& original, const std::string& copy) {
  std::lock_guard<std::mutex> lock(mutex_);
  duplicates_ << hash << ',' << size << ',' << csv_escape(original) << ',' << csv_escape(copy) << '\n';
  require_healthy();
}

void ReportWriter::finish(const Summary& summary) {
  std::lock_guard<std::mutex> lock(mutex_);
  if (finished_) return;
  json_ << "\n  ],\n  \"summary\": {\"files\":" << summary.files << ",\"directories\":" << summary.directories << ",\"bytes\":" << summary.bytes
        << ",\"warnings\":" << summary.warnings << ",\"duplicate_files\":" << summary.duplicate_files << ",\"duplicate_bytes\":" << summary.duplicate_bytes
        << ",\"peak_queue_depth\":" << summary.peak_queue_depth << ",\"elapsed_seconds\":" << std::fixed << std::setprecision(3) << summary.elapsed_seconds
        << ",\"cpu_seconds\":" << summary.cpu_seconds << "}\n}\n";
  json_.flush(); csv_.flush(); warnings_.flush(); duplicates_.flush();
  require_healthy();
  finished_ = true;
}

void ReportWriter::require_healthy() const {
  if (!json_ || !csv_ || !warnings_ || !duplicates_) throw std::runtime_error("report output write failed");
}

}  // namespace fei

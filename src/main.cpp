#include "fei/indexer.hpp"

#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <stdexcept>
#include <string>

namespace {

std::size_t parse_threads(const std::string& value) {
  std::size_t position = 0;
  const auto parsed = std::stoull(value, &position);
  if (position != value.size() || parsed == 0 || parsed > 256) throw std::runtime_error("--threads must be between 1 and 256");
  return static_cast<std::size_t>(parsed);
}

fei::IndexOptions parse_index_options(int argc, char** argv, int first) {
  if (first >= argc) throw std::runtime_error("missing scan root");
  fei::IndexOptions options;
  options.root = argv[first++];
  while (first < argc) {
    const std::string flag = argv[first++];
    if (flag == "--threads" && first < argc) options.threads = parse_threads(argv[first++]);
    else if (flag == "--out" && first < argc) options.output = argv[first++];
    else throw std::runtime_error("unknown or incomplete option: " + flag);
  }
  return options;
}

void print_summary(const fei::Summary& summary) {
  const double mib = static_cast<double>(summary.bytes) / (1024.0 * 1024.0);
  const double rate = summary.elapsed_seconds == 0.0 ? 0.0 : static_cast<double>(summary.files) / summary.elapsed_seconds;
  std::cout << "[INFO] Indexed " << summary.files << " files in " << summary.directories << " directories (" << std::fixed << std::setprecision(2) << mib << " MiB)\n"
            << "[INFO] Duplicates: " << summary.duplicate_files << " files, " << (static_cast<double>(summary.duplicate_bytes) / (1024.0 * 1024.0)) << " MiB reclaimable\n"
            << "[INFO] Throughput: " << rate << " files/s; CPU: " << summary.cpu_seconds << " s; peak queue: " << summary.peak_queue_depth
            << "; warnings: " << summary.warnings << "; elapsed: " << std::setprecision(3) << summary.elapsed_seconds << " s\n";
}

double report_number(const std::string& document, const std::string& key) {
  const std::size_t summary = document.find("\"summary\"");
  const std::string marker = "\"" + key + "\":";
  const std::size_t start = document.find(marker, summary);
  if (summary == std::string::npos || start == std::string::npos) throw std::runtime_error("invalid report: missing " + key);
  const std::size_t end = document.find_first_of(",}", start + marker.size());
  if (end == std::string::npos) throw std::runtime_error("invalid report: malformed " + key);
  return std::stod(document.substr(start + marker.size(), end - start - marker.size()));
}

fei::Summary read_summary(const std::filesystem::path& report) {
  std::ifstream input(report);
  if (!input) throw std::runtime_error("cannot read report: " + report.string());
  const std::string document((std::istreambuf_iterator<char>(input)), std::istreambuf_iterator<char>());
  fei::Summary summary;
  summary.files = static_cast<std::uint64_t>(report_number(document, "files"));
  summary.directories = static_cast<std::uint64_t>(report_number(document, "directories"));
  summary.bytes = static_cast<std::uint64_t>(report_number(document, "bytes"));
  summary.warnings = static_cast<std::uint64_t>(report_number(document, "warnings"));
  summary.duplicate_files = static_cast<std::uint64_t>(report_number(document, "duplicate_files"));
  summary.duplicate_bytes = static_cast<std::uint64_t>(report_number(document, "duplicate_bytes"));
  summary.peak_queue_depth = static_cast<std::uint64_t>(report_number(document, "peak_queue_depth"));
  summary.elapsed_seconds = report_number(document, "elapsed_seconds");
  summary.cpu_seconds = report_number(document, "cpu_seconds");
  return summary;
}

int benchmark(int argc, char** argv) {
  const fei::IndexOptions base = parse_index_options(argc, argv, 2);
  std::filesystem::create_directories(base.output);
  std::ofstream output(base.output / "benchmark.csv", std::ios::trunc);
  if (!output) throw std::runtime_error("cannot create benchmark.csv");
  output << "threads,files,bytes,elapsed_seconds,cpu_seconds,files_per_second,peak_queue_depth,warnings\n";
  for (const std::size_t threads : {std::size_t{1}, std::size_t{2}, std::size_t{4}, std::size_t{8}}) {
    fei::IndexOptions run = base;
    run.threads = threads;
    run.output = base.output / ("run_" + std::to_string(threads));
    std::cout << "[INFO] Benchmarking with " << threads << " worker(s)\n";
    const fei::Summary summary = fei::index(run);
    const double rate = summary.elapsed_seconds == 0.0 ? 0.0 : static_cast<double>(summary.files) / summary.elapsed_seconds;
    output << threads << ',' << summary.files << ',' << summary.bytes << ',' << summary.elapsed_seconds << ',' << summary.cpu_seconds << ',' << rate << ',' << summary.peak_queue_depth << ',' << summary.warnings << '\n';
    print_summary(summary);
  }
  if (!output) throw std::runtime_error("benchmark.csv write failed");
  return 0;
}

int show_duplicates(const std::filesystem::path& source) {
  const std::filesystem::path report = std::filesystem::is_directory(source) ? source / "duplicates.csv" : source;
  std::ifstream input(report);
  if (!input) throw std::runtime_error("cannot read duplicate report: " + report.string());
  std::string line;
  std::uint64_t duplicates = 0;
  if (std::getline(input, line)) std::cout << line << '\n';
  while (std::getline(input, line)) { std::cout << line << '\n'; ++duplicates; }
  std::cout << duplicates << " duplicate evidence file(s)\n";
  return 0;
}

void usage() {
  std::cout << "Forensic Evidence Indexer\n\n"
            << "  evidence_indexer index ROOT [--threads N] [--out DIR]\n"
            << "  evidence_indexer stats REPORT_JSON\n"
            << "  evidence_indexer duplicates REPORT_DIR_OR_CSV\n"
            << "  evidence_indexer benchmark ROOT [--out DIR]\n\n"
            << "The scanner only reads source files, skips all symbolic links, and requires reports outside the scan root.\n";
}

}  // namespace

int main(int argc, char** argv) {
  try {
    if (argc < 2 || std::string(argv[1]) == "help" || std::string(argv[1]) == "--help") { usage(); return 0; }
    const std::string command = argv[1];
    if (command == "index") { std::cout << "[INFO] Starting read-only evidence indexing\n"; print_summary(fei::index(parse_index_options(argc, argv, 2))); return 0; }
    if (command == "stats") { if (argc != 3) throw std::runtime_error("usage: evidence_indexer stats REPORT_JSON"); print_summary(read_summary(argv[2])); return 0; }
    if (command == "duplicates") { if (argc != 3) throw std::runtime_error("usage: evidence_indexer duplicates REPORT_DIR_OR_CSV"); return show_duplicates(argv[2]); }
    if (command == "benchmark") return benchmark(argc, argv);
    throw std::runtime_error("unknown command: " + command);
  } catch (const std::exception& error) {
    std::cerr << "[ERROR] " << error.what() << '\n';
    return 1;
  }
}

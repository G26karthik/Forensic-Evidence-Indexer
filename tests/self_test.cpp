#include "fei/indexer.hpp"

#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>

int main() {
  const std::filesystem::path root = std::filesystem::temp_directory_path() / "fei-self-test-input";
  std::filesystem::path output = root;
  output += "-output";
  std::error_code error;
  std::filesystem::remove_all(root, error);
  std::filesystem::remove_all(output, error);
  std::filesystem::create_directories(root / "nested");
  { std::ofstream(root / "original.txt") << "abc"; std::ofstream(root / "nested" / "duplicate.txt") << "abc"; std::ofstream(root / "nested" / "other.txt") << "different"; }
  try {
    const fei::Summary summary = fei::index({root, output, 2});
    std::ifstream json(output / "report.json");
    const std::string contents((std::istreambuf_iterator<char>(json)), std::istreambuf_iterator<char>());
    const bool valid = summary.files == 3 && summary.duplicate_files == 1 && summary.warnings == 0 &&
                       contents.find("ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad") != std::string::npos &&
                       std::filesystem::exists(output / "duplicates.csv") && std::filesystem::exists(output / "warnings.csv");
    json.close();
    std::filesystem::remove_all(root);
    std::filesystem::remove_all(output);
    if (!valid) throw std::runtime_error("self-test assertion failed");
    std::cout << "self-test passed\n";
    return 0;
  } catch (...) {
    std::filesystem::remove_all(root, error);
    std::filesystem::remove_all(output, error);
    throw;
  }
}

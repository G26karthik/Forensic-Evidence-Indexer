#include "fei/hash_engine.hpp"

#include <filesystem>
#include <fstream>
#include <iostream>

int main() {
  const std::filesystem::path file = std::filesystem::temp_directory_path() / "fei-hash-test.txt";
  { std::ofstream(file, std::ios::binary) << "abc"; }
  const fei::HashResult result = fei::sha256_file(file);
  std::error_code error;
  std::filesystem::remove(file, error);
  if (result.digest != "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad") return 1;
  std::cout << "hash test passed\n";
  return 0;
}

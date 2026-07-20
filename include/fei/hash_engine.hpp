#pragma once

#include <filesystem>
#include <string>

namespace fei {

struct HashResult { std::string digest, error; };
HashResult sha256_file(const std::filesystem::path& path);

}  // namespace fei

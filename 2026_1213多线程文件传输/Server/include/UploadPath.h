#pragma once

#include <filesystem>
#include <string_view>

namespace upload_path {

bool IsValidMd5(std::string_view md5);

std::filesystem::path BuildFinalPath(
    const std::filesystem::path& upload_root,
    std::string_view md5,
    std::string_view original_name);

std::filesystem::path BuildPartPath(
    const std::filesystem::path& final_path);

} // namespace upload_path

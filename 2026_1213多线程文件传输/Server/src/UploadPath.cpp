#include "UploadPath.h"

#include <algorithm>
#include <cctype>
#include <stdexcept>
#include <string>

namespace {

std::string NormalizeMd5(std::string_view md5)
{
    if (md5.size() != 32 ||
        !std::all_of(md5.begin(), md5.end(), [](unsigned char ch) {
            return std::isxdigit(ch) != 0;
        })) {
        throw std::invalid_argument("md5 must contain exactly 32 hex digits");
    }

    std::string normalized(md5);
    std::transform(
        normalized.begin(),
        normalized.end(),
        normalized.begin(),
        [](unsigned char ch) {
            return static_cast<char>(std::tolower(ch));
        });
    return normalized;
}

std::string MakeSafeOriginalName(std::string_view original_name)
{
    const auto separator = original_name.find_last_of("/\\");
    if (separator != std::string_view::npos) {
        original_name.remove_prefix(separator + 1);
    }

    std::string safe_name;
    safe_name.reserve(original_name.size());

    for (const unsigned char ch : original_name) {
        const bool invalid_windows_char =
            ch == '<' || ch == '>' || ch == ':' || ch == '"' ||
            ch == '/' || ch == '\\' || ch == '|' || ch == '?' ||
            ch == '*';
        const bool control_char = ch < 0x20 || ch == 0x7f;

        safe_name.push_back(
            invalid_windows_char || control_char
                ? '_'
                : static_cast<char>(ch));
    }

    while (!safe_name.empty() &&
           (safe_name.back() == ' ' || safe_name.back() == '.')) {
        safe_name.pop_back();
    }

    if (safe_name.empty() || safe_name == "." || safe_name == "..") {
        return "file";
    }

    return safe_name;
}

} // namespace

namespace upload_path {

bool IsValidMd5(std::string_view md5)
{
    return md5.size() == 32 &&
        std::all_of(md5.begin(), md5.end(), [](unsigned char ch) {
            return std::isxdigit(ch) != 0;
        });
}

std::filesystem::path BuildFinalPath(
    const std::filesystem::path& upload_root,
    std::string_view md5,
    std::string_view original_name)
{
    const std::string normalized_md5 = NormalizeMd5(md5);
    const std::string safe_name = MakeSafeOriginalName(original_name);

    return upload_root / (normalized_md5 + "_" + safe_name);
}

std::filesystem::path BuildPartPath(
    const std::filesystem::path& final_path)
{
    if (final_path.empty() || final_path.filename().empty()) {
        throw std::invalid_argument("final upload path must name a file");
    }

    std::filesystem::path part_path = final_path;
    part_path += ".part";
    return part_path;
}

} // namespace upload_path

#include "ConfigMgr.h"

#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <string>
#include <vector>

#ifdef _WIN32
#include <windows.h>
#endif

std::string trim(const std::string& str) {
	std::size_t f_pos = str.find_first_not_of(" \n\r\t");
	if (f_pos == std::string::npos) {
		return "";
	}

	std::size_t l_pos = str.find_last_not_of(" \n\r\t");
	return str.substr(f_pos, l_pos - f_pos + 1);
}

namespace {

    std::filesystem::path GetExecutablePath()
    {
#ifdef _WIN32
        std::vector<wchar_t> buffer(32768);

        const DWORD length = GetModuleFileNameW(
            nullptr,
            buffer.data(),
            static_cast<DWORD>(buffer.size()));

        if (length == 0 || length >= buffer.size()) {
            throw std::runtime_error("Failed to get executable path");
        }

        return std::filesystem::path(
            std::wstring(buffer.data(), length));
#elif defined(__linux__)
        return std::filesystem::read_symlink("/proc/self/exe");
#else
        throw std::runtime_error("Unsupported platform");
#endif
    }

} // namespace


ConfigMgr::ConfigMgr() {
    const std::filesystem::path configPath =
        GetExecutablePath().parent_path()
        / "config"
        / "config.ini";

    std::ifstream configFile(configPath);
    if (!configFile.is_open()) {
        throw std::runtime_error(
            "Cannot open config file: " + configPath.string());
    }
    
    std::string line;
    std::string sectionInfo_name;
    while (std::getline(configFile, line)) {
        line = trim(line);

        if (line.empty() || line[0] == ';' || line[0] == '#') continue;

        if (line.front() == '[' && line.back() == ']') {
            sectionInfo_name = line.substr(1, line.size() - 2);
        }
        else {
            std::size_t pos = line.find('=');
            if (pos == std::string::npos) {
                continue;
            }

            std::string key = trim(line.substr(0, pos));
            std::string val = trim(line.substr(pos + 1));

            if (!key.empty() && !sectionInfo_name.empty()) {
                _config_map[sectionInfo_name][key] = val;
            }
        }
    }
}

std::filesystem::path ConfigMgr::GetUploadRoot() const
{
    const auto storage_it = _config_map.find("Storage");
    if (storage_it == _config_map.end()) {
        throw std::runtime_error("Missing [Storage] section in config.ini");
    }

    const auto path_it =
        storage_it->second._section_datas.find("UploadPath");
    if (path_it == storage_it->second._section_datas.end() ||
        path_it->second.empty()) {
        throw std::runtime_error("Missing Storage/UploadPath in config.ini");
    }

    std::filesystem::path upload_root(path_it->second);
    if (upload_root.is_relative()) {
        upload_root = GetExecutablePath().parent_path() / upload_root;
    }

    return upload_root.lexically_normal();
}

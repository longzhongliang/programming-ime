#include "tsf/settings.h"

#include <cctype>
#include <fstream>
#include <shlobj.h>
#include <system_error>
#include <utility>

namespace code_first_pinyin {

SettingsStore::SettingsStore() : path_(DefaultPath()) {}

SettingsStore::SettingsStore(std::filesystem::path path) : path_(std::move(path)) {}

Settings SettingsStore::Load() const {
    std::ifstream file(path_);
    if (!file) {
        return {};
    }
    const std::string json{std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
    return FromJson(json);
}

bool SettingsStore::Save(const Settings& settings) const {
    std::error_code error;
    const auto directory = path_.parent_path();
    if (!directory.empty()) {
        std::filesystem::create_directories(directory, error);
        if (error) {
            return false;
        }
    }

    std::ofstream file(path_, std::ios::trunc);
    if (!file) {
        return false;
    }
    file << ToJson(settings);
    return static_cast<bool>(file);
}

Settings SettingsStore::FromJson(std::string_view json) {
    // The store deliberately accepts only its own two-value schema. It has no
    // fields for source text, candidate history, or any network destination.
    std::string compact;
    compact.reserve(json.size());
    for (const auto character : json) {
        if (!std::isspace(static_cast<unsigned char>(character))) {
            compact.push_back(character);
        }
    }
    if (compact == "{\"mode\":\"manual\"}") {
        return {InputMode::Manual};
    }
    return {InputMode::Automatic};
}

std::string SettingsStore::ToJson(const Settings& settings) {
    const auto mode = settings.input_mode == InputMode::Manual ? "manual" : "automatic";
    return std::string{"{\n  \"mode\": \""} + mode + "\"\n}\n";
}

std::filesystem::path SettingsStore::DefaultPath() {
    PWSTR local_app_data = nullptr;
    const auto result = SHGetKnownFolderPath(FOLDERID_LocalAppData, KF_FLAG_DEFAULT, nullptr,
                                             &local_app_data);
    if (SUCCEEDED(result) && local_app_data != nullptr) {
        const std::filesystem::path path = std::filesystem::path(local_app_data) /
                                           L"CodeFirstPinyinIme" / L"settings.json";
        CoTaskMemFree(local_app_data);
        return path;
    }
    if (local_app_data != nullptr) {
        CoTaskMemFree(local_app_data);
    }
    return L"settings.json";
}

}  // namespace code_first_pinyin

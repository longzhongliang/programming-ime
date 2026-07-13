#pragma once

#include "core/intent_classifier.h"

#include <filesystem>
#include <string>
#include <string_view>

namespace code_first_pinyin {

struct Settings {
    InputMode input_mode{InputMode::Automatic};
};

class SettingsStore {
public:
    SettingsStore();
    explicit SettingsStore(std::filesystem::path path);

    [[nodiscard]] Settings Load() const;
    [[nodiscard]] bool Save(const Settings& settings) const;

    [[nodiscard]] static Settings FromJson(std::string_view json);
    [[nodiscard]] static std::string ToJson(const Settings& settings);
    [[nodiscard]] static std::filesystem::path DefaultPath();

private:
    std::filesystem::path path_;
};

}  // namespace code_first_pinyin

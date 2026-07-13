#pragma once

#include <cstddef>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace code_first_pinyin {

struct Candidate {
    std::string text;
    int score{};
};

class PinyinEngine {
public:
    [[nodiscard]] static PinyinEngine LoadFromTsv(const std::string& path);
    [[nodiscard]] static PinyinEngine LoadFromTsv(const std::filesystem::path& path);

    [[nodiscard]] bool CanParse(std::string_view reading) const;
    [[nodiscard]] std::vector<Candidate> Lookup(
        std::string_view reading, std::size_t limit = 9) const;

private:
    struct Entry {
        std::string reading;
        std::string text;
        int weight{};
    };

    std::vector<Entry> entries_;
};

}  // namespace code_first_pinyin

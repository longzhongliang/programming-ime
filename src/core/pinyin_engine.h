#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace code_first_pinyin {

struct Candidate {
    std::string text;
    std::int64_t score{};
};

class PinyinEngine {
public:
    [[nodiscard]] static PinyinEngine LoadFromTsv(const std::string& path);
    [[nodiscard]] static PinyinEngine LoadFromTsv(const std::filesystem::path& path);

    [[nodiscard]] bool CanParse(std::string_view reading) const;
    [[nodiscard]] bool HasReadingPrefix(std::string_view reading) const;
    [[nodiscard]] std::vector<Candidate> Lookup(
        std::string_view reading, std::size_t limit = 9) const;

private:
    struct Entry {
        std::string reading;
        std::string text;
        std::int64_t weight{};
    };

    std::vector<Entry> entries_;
    std::size_t maximum_reading_length_{};
};

}  // namespace code_first_pinyin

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

struct CandidatePage {
    std::vector<Candidate> candidates;
    bool has_more{false};
};

class PinyinCandidateCursor {
public:
    [[nodiscard]] CandidatePage NextPage(std::size_t page_size);
    [[nodiscard]] CandidatePage PreviousPage();

private:
    friend class PinyinEngine;
    explicit PinyinCandidateCursor(std::vector<Candidate> candidates);

    std::vector<Candidate> candidates_;
    std::vector<CandidatePage> pages_;
    std::size_t next_index_{};
    std::size_t current_page_{};
    std::size_t page_size_{};
};

class PinyinEngine {
public:
    [[nodiscard]] static PinyinEngine LoadFromTsv(const std::string& path);
    [[nodiscard]] static PinyinEngine LoadFromTsv(const std::filesystem::path& path);

    [[nodiscard]] bool CanParse(std::string_view reading) const;
    [[nodiscard]] bool HasReadingPrefix(std::string_view reading) const;
    [[nodiscard]] PinyinCandidateCursor StartLookup(std::string_view reading) const;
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

    [[nodiscard]] std::vector<Candidate> BuildCandidates(std::string_view reading) const;
};

}  // namespace code_first_pinyin

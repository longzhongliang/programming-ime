#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <memory>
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
    PinyinCandidateCursor(PinyinCandidateCursor&&) noexcept;
    PinyinCandidateCursor& operator=(PinyinCandidateCursor&&) noexcept;
    ~PinyinCandidateCursor();

    PinyinCandidateCursor(const PinyinCandidateCursor&) = delete;
    PinyinCandidateCursor& operator=(const PinyinCandidateCursor&) = delete;

    [[nodiscard]] CandidatePage NextPage(std::size_t page_size);
    [[nodiscard]] CandidatePage PreviousPage();
    [[nodiscard]] std::size_t explored_state_count() const noexcept;

private:
    friend class PinyinEngine;
    struct Search;
    explicit PinyinCandidateCursor(std::unique_ptr<Search> search);

    std::unique_ptr<Search> search_;
    std::vector<CandidatePage> pages_;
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
};

}  // namespace code_first_pinyin

#include "core/pinyin_engine.h"

#include <algorithm>
#include <charconv>
#include <fstream>
#include <limits>
#include <stdexcept>
#include <string>
#include <unordered_set>
#include <utility>

namespace code_first_pinyin {

namespace {

constexpr std::int64_t kExactReadingBonus = 1'000'000'000'000;

bool IsLowerAsciiReading(std::string_view reading) {
    return !reading.empty() && std::all_of(reading.begin(), reading.end(), [](char character) {
        return character >= 'a' && character <= 'z';
    });
}

bool IsBetter(const Candidate& left, const Candidate& right) {
    if (left.score != right.score) {
        return left.score > right.score;
    }
    return left.text < right.text;
}

void SortDeduplicateAndLimit(std::vector<Candidate>& candidates, std::size_t limit) {
    std::sort(candidates.begin(), candidates.end(), IsBetter);

    std::vector<Candidate> unique;
    unique.reserve(std::min(candidates.size(), limit));
    std::unordered_set<std::string> seen_text;
    seen_text.reserve(candidates.size());
    for (const auto& candidate : candidates) {
        // Candidates are already sorted, so the first insertion preserves the
        // public score/text ordering while avoiding quadratic duplicate scans.
        if (seen_text.insert(candidate.text).second) {
            unique.push_back(candidate);
            if (unique.size() == limit) {
                break;
            }
        }
    }
    candidates = std::move(unique);
}

}  // namespace

PinyinCandidateCursor::PinyinCandidateCursor(std::vector<Candidate> candidates)
    : candidates_(std::move(candidates)) {}

CandidatePage PinyinCandidateCursor::NextPage(std::size_t page_size) {
    if (page_size == 0 || (page_size_ != 0 && page_size != page_size_)) {
        return {};
    }
    if (page_size_ == 0) {
        page_size_ = page_size;
    }
    if (!pages_.empty() && current_page_ + 1 < pages_.size()) {
        ++current_page_;
        auto page = pages_[current_page_];
        page.has_more = current_page_ + 1 < pages_.size() || next_index_ < candidates_.size();
        return page;
    }
    if (next_index_ >= candidates_.size()) {
        return {};
    }
    const auto page_count = (std::min)(page_size, candidates_.size() - next_index_);
    const auto end = next_index_ + page_count;
    CandidatePage page;
    page.candidates.assign(candidates_.begin() + static_cast<std::ptrdiff_t>(next_index_),
                           candidates_.begin() + static_cast<std::ptrdiff_t>(end));
    next_index_ = end;
    page.has_more = next_index_ < candidates_.size();
    pages_.push_back(page);
    current_page_ = pages_.size() - 1;
    return page;
}

CandidatePage PinyinCandidateCursor::PreviousPage() {
    if (pages_.empty() || current_page_ == 0) {
        return {};
    }
    --current_page_;
    auto page = pages_[current_page_];
    page.has_more = true;
    return page;
}

PinyinEngine PinyinEngine::LoadFromTsv(const std::string& path) {
    return LoadFromTsv(std::filesystem::path(path));
}

PinyinEngine PinyinEngine::LoadFromTsv(const std::filesystem::path& path) {
    std::ifstream file(path);
    if (!file) {
        throw std::runtime_error("Unable to open local pinyin dictionary");
    }

    PinyinEngine engine;
    std::string line;
    while (std::getline(file, line)) {
        if (line.empty() || line.front() == '#') {
            continue;
        }

        const auto first_tab = line.find('\t');
        const auto second_tab = line.find('\t', first_tab == std::string::npos ? 0 : first_tab + 1);
        if (first_tab == std::string::npos || second_tab == std::string::npos) {
            continue;
        }

        const auto reading = line.substr(0, first_tab);
        const auto text = line.substr(first_tab + 1, second_tab - first_tab - 1);
        if (!IsLowerAsciiReading(reading) || text.empty()) {
            continue;
        }

        std::int64_t weight = 0;
        const auto weight_text = std::string_view(line).substr(second_tab + 1);
        const auto parse_result = std::from_chars(
            weight_text.data(), weight_text.data() + weight_text.size(), weight);
        if (parse_result.ec == std::errc{} && parse_result.ptr == weight_text.data() + weight_text.size()) {
            engine.maximum_reading_length_ =
                (std::max)(engine.maximum_reading_length_, reading.size());
            engine.entries_.push_back({reading, text, weight});
        }
    }
    std::sort(engine.entries_.begin(), engine.entries_.end(), [](const Entry& left, const Entry& right) {
        if (left.reading != right.reading) {
            return left.reading < right.reading;
        }
        if (left.weight != right.weight) {
            return left.weight > right.weight;
        }
        return left.text < right.text;
    });
    return engine;
}

bool PinyinEngine::CanParse(std::string_view reading) const {
    auto cursor = StartLookup(reading);
    return !cursor.NextPage(1).candidates.empty();
}

bool PinyinEngine::HasReadingPrefix(std::string_view reading) const {
    if (!IsLowerAsciiReading(reading)) {
        return false;
    }
    const auto entry = std::lower_bound(
        entries_.begin(), entries_.end(), reading,
        [](const Entry& candidate, std::string_view value) { return candidate.reading < value; });
    return entry != entries_.end() && entry->reading.starts_with(reading);
}

std::vector<Candidate> PinyinEngine::Lookup(
    std::string_view reading, std::size_t limit) const {
    return StartLookup(reading).NextPage(limit).candidates;
}

PinyinCandidateCursor PinyinEngine::StartLookup(std::string_view reading) const {
    return PinyinCandidateCursor(BuildCandidates(reading));
}

std::vector<Candidate> PinyinEngine::BuildCandidates(std::string_view reading) const {
    if (!IsLowerAsciiReading(reading)) {
        return {};
    }

    std::vector<std::vector<Candidate>> paths(reading.size() + 1);
    paths.front().push_back({"", 0});

    for (std::size_t start = 0; start < reading.size(); ++start) {
        if (paths[start].empty()) {
            continue;
        }

        const auto maximum_length =
            (std::min)(maximum_reading_length_, reading.size() - start);
        for (std::size_t length = 1; length <= maximum_length; ++length) {
            const auto key = reading.substr(start, length);
            const auto first = std::lower_bound(
                entries_.begin(), entries_.end(), key,
                [](const Entry& entry, std::string_view value) { return entry.reading < value; });
            if (first == entries_.end() || first->reading != key) {
                continue;
            }
            const auto last = std::upper_bound(
                first, entries_.end(), key,
                [](std::string_view value, const Entry& entry) { return value < entry.reading; });
            const auto end = start + length;
            for (const auto& path : paths[start]) {
                for (auto entry = first; entry != last; ++entry) {
                    const auto exact_bonus = start == 0 && end == reading.size()
                                                 ? kExactReadingBonus
                                                 : 0;
                    paths[end].push_back(
                        {path.text + entry->text, path.score + entry->weight + exact_bonus});
                }
            }
            // A cursor retains one stable ranking snapshot. Do not truncate an
            // intermediate path merely because the caller currently displays
            // one page; later pages must be reachable without a re-query.
            SortDeduplicateAndLimit(paths[end], (std::numeric_limits<std::size_t>::max)());
        }
    }

    auto candidates = std::move(paths.back());
    SortDeduplicateAndLimit(candidates, (std::numeric_limits<std::size_t>::max)());
    return candidates;
}

}  // namespace code_first_pinyin

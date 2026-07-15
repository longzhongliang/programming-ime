#include "core/pinyin_engine.h"

#include <algorithm>
#include <charconv>
#include <fstream>
#include <stdexcept>
#include <string>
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
    for (const auto& candidate : candidates) {
        const auto duplicate = std::find_if(unique.begin(), unique.end(), [&](const Candidate& prior) {
            return prior.text == candidate.text;
        });
        if (duplicate == unique.end()) {
            unique.push_back(candidate);
            if (unique.size() == limit) {
                break;
            }
        }
    }
    candidates = std::move(unique);
}

}  // namespace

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
    return !Lookup(reading, 1).empty();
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
    if (!IsLowerAsciiReading(reading) || limit == 0) {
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
            // Keep intermediate combinatorics bounded while retaining stable ranking.
            SortDeduplicateAndLimit(paths[end], limit * 4);
        }
    }

    auto candidates = std::move(paths.back());
    SortDeduplicateAndLimit(candidates, limit);
    return candidates;
}

}  // namespace code_first_pinyin

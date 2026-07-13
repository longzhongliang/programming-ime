#include "core/pinyin_engine.h"

#include <algorithm>
#include <fstream>
#include <stdexcept>
#include <string>
#include <utility>

namespace code_first_pinyin {

namespace {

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

        try {
            engine.entries_.push_back({reading, text, std::stoi(line.substr(second_tab + 1))});
        } catch (const std::exception&) {
            // A malformed dictionary row is ignored rather than breaking input.
        }
    }
    return engine;
}

bool PinyinEngine::CanParse(std::string_view reading) const {
    return !Lookup(reading, 1).empty();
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

        for (const auto& entry : entries_) {
            const auto end = start + entry.reading.size();
            if (end > reading.size() || reading.substr(start, entry.reading.size()) != entry.reading) {
                continue;
            }

            for (const auto& path : paths[start]) {
                paths[end].push_back({path.text + entry.text, path.score + entry.weight});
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

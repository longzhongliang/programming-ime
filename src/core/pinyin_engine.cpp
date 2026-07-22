#include "core/pinyin_engine.h"

#include <algorithm>
#include <charconv>
#include <fstream>
#include <limits>
#include <optional>
#include <queue>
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

}  // namespace

struct PinyinCandidateCursor::Search {
    struct Edge {
        std::size_t end{};
        std::string text;
        std::int64_t score{};
    };

    struct State {
        std::size_t position{};
        std::string text;
        std::int64_t score{};
        std::int64_t optimistic_score{};
        std::string optimistic_text;
        std::size_t sequence{};
    };

    struct WorseState {
        bool operator()(const State& left, const State& right) const {
            if (left.optimistic_score != right.optimistic_score) {
                return left.optimistic_score < right.optimistic_score;
            }
            if (left.optimistic_text != right.optimistic_text) {
                return left.optimistic_text > right.optimistic_text;
            }
            return left.sequence > right.sequence;
        }
    };

    Search() = default;

    Search(std::size_t reading_length, std::vector<std::vector<Edge>> edges)
        : end_position(reading_length), edges_by_start(std::move(edges)) {
        constexpr auto unreachable = (std::numeric_limits<std::int64_t>::lowest)() / 4;
        best_suffix_score.assign(reading_length + 1, unreachable);
        best_suffix_text.resize(reading_length + 1);
        best_suffix_score[reading_length] = 0;

        for (std::size_t position = reading_length; position-- > 0;) {
            for (const auto& edge : edges_by_start[position]) {
                if (best_suffix_score[edge.end] == unreachable) {
                    continue;
                }
                const auto score = edge.score + best_suffix_score[edge.end];
                const auto text = edge.text + best_suffix_text[edge.end];
                if (score > best_suffix_score[position] ||
                    (score == best_suffix_score[position] &&
                     (best_suffix_text[position].empty() || text < best_suffix_text[position]))) {
                    best_suffix_score[position] = score;
                    best_suffix_text[position] = text;
                }
            }
        }

        if (reading_length != 0 && best_suffix_score[0] != unreachable) {
            frontier.push({0, "", 0, best_suffix_score[0], best_suffix_text[0], next_sequence++});
        }
    }

    [[nodiscard]] std::optional<Candidate> TakeCandidate() {
        if (buffered_candidate.has_value()) {
            auto candidate = std::move(buffered_candidate);
            buffered_candidate.reset();
            return candidate;
        }
        return GenerateCandidate();
    }

    [[nodiscard]] bool HasCandidate() {
        if (!buffered_candidate.has_value()) {
            buffered_candidate = GenerateCandidate();
        }
        return buffered_candidate.has_value();
    }

    [[nodiscard]] std::optional<Candidate> GenerateCandidate() {
        while (!frontier.empty()) {
            auto state = frontier.top();
            frontier.pop();
            ++explored_states;

            if (state.position == end_position) {
                if (emitted_text.insert(state.text).second) {
                    return Candidate{std::move(state.text), state.score};
                }
                continue;
            }

            for (const auto& edge : edges_by_start[state.position]) {
                const auto suffix_score = best_suffix_score[edge.end];
                if (suffix_score == (std::numeric_limits<std::int64_t>::lowest)() / 4) {
                    continue;
                }
                auto text = state.text + edge.text;
                const auto score = state.score + edge.score;
                frontier.push({edge.end, text, score, score + suffix_score,
                               text + best_suffix_text[edge.end], next_sequence++});
            }
        }
        return std::nullopt;
    }

    std::size_t end_position{};
    std::vector<std::vector<Edge>> edges_by_start;
    std::vector<std::int64_t> best_suffix_score;
    std::vector<std::string> best_suffix_text;
    std::priority_queue<State, std::vector<State>, WorseState> frontier;
    std::unordered_set<std::string> emitted_text;
    std::optional<Candidate> buffered_candidate;
    std::size_t next_sequence{};
    std::size_t explored_states{};
};

PinyinCandidateCursor::PinyinCandidateCursor(std::unique_ptr<Search> search)
    : search_(std::move(search)) {}

PinyinCandidateCursor::PinyinCandidateCursor(PinyinCandidateCursor&&) noexcept = default;
PinyinCandidateCursor& PinyinCandidateCursor::operator=(PinyinCandidateCursor&&) noexcept = default;
PinyinCandidateCursor::~PinyinCandidateCursor() = default;

CandidatePage PinyinCandidateCursor::NextPage(std::size_t page_size) {
    if (page_size == 0 || (page_size_ != 0 && page_size != page_size_)) {
        return {};
    }
    if (page_size_ == 0) {
        page_size_ = page_size;
    }
    if (search_ == nullptr) {
        return {};
    }
    if (!pages_.empty() && current_page_ + 1 < pages_.size()) {
        ++current_page_;
        return pages_[current_page_];
    }

    CandidatePage page;
    page.candidates.reserve(page_size);
    while (page.candidates.size() < page_size) {
        auto candidate = search_->TakeCandidate();
        if (!candidate.has_value()) {
            break;
        }
        page.candidates.push_back(std::move(*candidate));
    }
    if (page.candidates.empty()) {
        return {};
    }
    page.has_more = search_->HasCandidate();
    pages_.push_back(page);
    current_page_ = pages_.size() - 1;
    return page;
}

std::size_t PinyinCandidateCursor::explored_state_count() const noexcept {
    return search_ == nullptr ? 0 : search_->explored_states;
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
    if (!IsLowerAsciiReading(reading)) {
        return PinyinCandidateCursor(std::make_unique<PinyinCandidateCursor::Search>());
    }

    using Search = PinyinCandidateCursor::Search;
    std::vector<std::vector<Search::Edge>> edges_by_start(reading.size());
    for (std::size_t start = 0; start < reading.size(); ++start) {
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
            for (auto entry = first; entry != last; ++entry) {
                const auto exact_bonus = start == 0 && end == reading.size()
                                             ? kExactReadingBonus
                                             : 0;
                edges_by_start[start].push_back(
                    {end, entry->text, entry->weight + exact_bonus});
            }
        }
        std::sort(edges_by_start[start].begin(), edges_by_start[start].end(),
                  [](const Search::Edge& left, const Search::Edge& right) {
                      if (left.score != right.score) {
                          return left.score > right.score;
                      }
                      if (left.text != right.text) {
                          return left.text < right.text;
                      }
                      return left.end < right.end;
                  });
    }

    return PinyinCandidateCursor(
        std::make_unique<Search>(reading.size(), std::move(edges_by_start)));
}

}  // namespace code_first_pinyin

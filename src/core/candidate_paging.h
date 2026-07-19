#pragma once

#include <cstddef>

namespace code_first_pinyin {

enum class CandidatePageKey {
    Other,
    Previous,
    Next,
    Digit1,
    Digit2,
    Digit3,
    Digit4,
    Digit5,
    Digit6,
    Digit7,
    Digit8,
    Digit9,
};

enum class CandidatePageAction {
    PassThrough,
    Stay,
    Previous,
    Next,
    Select,
};

struct CandidatePageState {
    std::size_t current_page{};
    bool has_next{};

    [[nodiscard]] bool has_previous() const noexcept { return current_page != 0; }
};

struct CandidatePageDecision {
    CandidatePageAction action{CandidatePageAction::PassThrough};
    std::size_t candidate_index{};
};

[[nodiscard]] CandidatePageDecision DecideCandidatePageKey(
    CandidatePageState state, CandidatePageKey key, bool candidates_active) noexcept;

}  // namespace code_first_pinyin

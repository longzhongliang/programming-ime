#include "core/candidate_paging.h"

namespace code_first_pinyin {

CandidatePageDecision DecideCandidatePageKey(CandidatePageState state,
                                             CandidatePageKey key,
                                             bool candidates_active) noexcept {
    if (!candidates_active) {
        return {};
    }
    if (key == CandidatePageKey::Previous) {
        return {state.has_previous() ? CandidatePageAction::Previous : CandidatePageAction::Stay};
    }
    if (key == CandidatePageKey::Next) {
        return {state.has_next ? CandidatePageAction::Next : CandidatePageAction::Stay};
    }
    const auto first_digit = static_cast<int>(CandidatePageKey::Digit1);
    const auto value = static_cast<int>(key);
    if (value >= first_digit && value <= static_cast<int>(CandidatePageKey::Digit9)) {
        return {CandidatePageAction::Select, static_cast<std::size_t>(value - first_digit)};
    }
    return {};
}

}  // namespace code_first_pinyin

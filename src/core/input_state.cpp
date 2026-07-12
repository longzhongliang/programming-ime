#include "core/input_state.h"

namespace code_first_pinyin {

namespace {

bool IsAsciiLetter(char key) {
    return (key >= 'a' && key <= 'z') || (key >= 'A' && key <= 'Z');
}

}  // namespace

InputResult InputState::Handle(char key) {
    if (key == '\x1b') {
        pending_letters_.clear();
        has_pending_candidates_ = false;
        return {InputAction::CancelCandidates};
    }

    if (IsAsciiLetter(key)) {
        pending_letters_.push_back(key);
        has_pending_candidates_ = true;
        return {InputAction::RefreshCandidates};
    }

    if (key >= '1' && key <= '9' && has_pending_candidates_) {
        const auto candidate_index = static_cast<std::size_t>(key - '1');
        pending_letters_.clear();
        has_pending_candidates_ = false;
        return {InputAction::SelectCandidate, candidate_index};
    }

    // Non-letter code keys (including Tab) must reach the host editor and
    // invalidate the range that would otherwise be eligible for replacement.
    pending_letters_.clear();
    has_pending_candidates_ = false;
    return {InputAction::PassThrough};
}

const std::string& InputState::pending_letters() const noexcept {
    return pending_letters_;
}

bool InputState::has_pending_candidates() const noexcept {
    return has_pending_candidates_;
}

}  // namespace code_first_pinyin

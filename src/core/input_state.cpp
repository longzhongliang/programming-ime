#include "core/input_state.h"

namespace code_first_pinyin {

namespace {

bool IsLowerAsciiLetter(char key) {
    return key >= 'a' && key <= 'z';
}

bool IsUpperAsciiLetter(char key) {
    return key >= 'A' && key <= 'Z';
}

}  // namespace

char ResolveAsciiLetter(char virtual_key, bool shift_pressed, bool caps_lock_on) noexcept {
    if (!IsUpperAsciiLetter(virtual_key)) {
        return virtual_key;
    }
    const bool uppercase = shift_pressed != caps_lock_on;
    return uppercase ? virtual_key : static_cast<char>(virtual_key - 'A' + 'a');
}

InputResult InputState::Handle(char key) {
    if (key == '\x1b') {
        pending_letters_.clear();
        has_pending_candidates_ = false;
        code_sequence_active_ = false;
        return {InputAction::CancelCandidates};
    }

    if (IsUpperAsciiLetter(key)) {
        pending_letters_.clear();
        has_pending_candidates_ = false;
        code_sequence_active_ = true;
        return {InputAction::PassThrough};
    }

    if (IsLowerAsciiLetter(key)) {
        if (code_sequence_active_) {
            return {InputAction::PassThrough};
        }
        pending_letters_.push_back(key);
        has_pending_candidates_ = true;
        return {InputAction::RefreshCandidates};
    }

    if (key >= '1' && key <= '9' && has_pending_candidates_) {
        const auto candidate_index = static_cast<std::size_t>(key - '1');
        pending_letters_.clear();
        has_pending_candidates_ = false;
        code_sequence_active_ = false;
        return {InputAction::SelectCandidate, candidate_index};
    }

    // Non-letter code keys (including Tab) must reach the host editor and
    // invalidate the range that would otherwise be eligible for replacement.
    pending_letters_.clear();
    has_pending_candidates_ = false;
    code_sequence_active_ = false;
    return {InputAction::PassThrough};
}

const std::string& InputState::pending_letters() const noexcept {
    return pending_letters_;
}

bool InputState::has_pending_candidates() const noexcept {
    return has_pending_candidates_;
}

}  // namespace code_first_pinyin

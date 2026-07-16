#pragma once

#include <cstddef>
#include <string>

namespace code_first_pinyin {

// Windows reports alphabetic virtual keys as 'A' through 'Z' regardless of
// modifiers. Resolve the character without consulting global keyboard state so
// all Shift/Caps Lock combinations remain directly unit-testable.
[[nodiscard]] char ResolveAsciiLetter(char virtual_key,
                                      bool shift_pressed,
                                      bool caps_lock_on) noexcept;

enum class InputAction {
    PassThrough,
    RefreshCandidates,
    SelectCandidate,
    CancelCandidates,
};

struct InputResult {
    InputAction action{InputAction::PassThrough};
    std::size_t candidate_index{0};
};

class InputState {
public:
    [[nodiscard]] InputResult Handle(char key);

    [[nodiscard]] const std::string& pending_letters() const noexcept;
    [[nodiscard]] bool has_pending_candidates() const noexcept;

private:
    std::string pending_letters_;
    bool has_pending_candidates_{false};
    bool code_sequence_active_{false};
};

}  // namespace code_first_pinyin

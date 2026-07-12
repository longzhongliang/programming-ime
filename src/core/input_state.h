#pragma once

#include <cstddef>
#include <string>

namespace code_first_pinyin {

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
};

}  // namespace code_first_pinyin

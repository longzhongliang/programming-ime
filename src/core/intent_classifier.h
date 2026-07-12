#pragma once

#include <string_view>

namespace code_first_pinyin {

enum class InputMode {
    Automatic,
    Manual,
};

class IntentClassifier {
public:
    [[nodiscard]] static bool ShouldOfferCandidates(
        std::string_view token, bool is_valid_pinyin, InputMode mode);
};

}  // namespace code_first_pinyin

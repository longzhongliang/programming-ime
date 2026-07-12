#include "core/intent_classifier.h"

namespace code_first_pinyin {

bool IntentClassifier::ShouldOfferCandidates(
    std::string_view token, bool is_valid_pinyin, InputMode mode) {
    if (!is_valid_pinyin) {
        return false;
    }
    if (mode == InputMode::Manual) {
        return true;
    }

    // Automatic mode only accepts a plain lowercase token. This filters the
    // most common code shapes: camelCase, snake_case, paths, URLs and digits.
    if (token.empty()) {
        return false;
    }
    for (const char character : token) {
        if (character < 'a' || character > 'z') {
            return false;
        }
    }

    return true;
}

}  // namespace code_first_pinyin

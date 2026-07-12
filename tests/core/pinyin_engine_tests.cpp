#include "core/intent_classifier.h"
#include "core/pinyin_engine.h"

#include <cstdlib>
#include <iostream>
#include <string_view>

namespace {

int failures = 0;

void expect(bool condition, std::string_view expression, std::string_view test_name) {
    if (!condition) {
        std::cerr << "FAIL " << test_name << ": " << expression << '\n';
        ++failures;
    }
}

code_first_pinyin::PinyinEngine load_engine() {
    return code_first_pinyin::PinyinEngine::LoadFromTsv("assets/pinyin_mvp.tsv");
}

void test_known_phrase_ranks_first() {
    const auto engine = load_engine();
    const auto candidates = engine.Lookup("nihao");

    const bool has_candidates = !candidates.empty();
    expect(has_candidates, "nihao has candidates", "known phrase");
    if (has_candidates) {
        expect(candidates.front().text == "你好", "full phrase ranks first", "known phrase");
    }
    expect(candidates.size() <= 9, "candidate list is limited to nine", "known phrase");
}

void test_invalid_reading_has_no_candidates() {
    const auto engine = load_engine();

    expect(!engine.CanParse("notpinyin"), "invalid reading cannot be parsed", "invalid reading");
    expect(engine.Lookup("notpinyin").empty(), "invalid reading has no candidates", "invalid reading");
}

void test_automatic_mode_rejects_code_shapes() {
    const auto engine = load_engine();

    expect(!code_first_pinyin::IntentClassifier::ShouldOfferCandidates(
               "getUser", true, code_first_pinyin::InputMode::Automatic),
           "camel case is code-like", "automatic classifier");
    expect(!code_first_pinyin::IntentClassifier::ShouldOfferCandidates(
               "user_id", true, code_first_pinyin::InputMode::Automatic),
           "underscore is code-like", "automatic classifier");
    expect(!code_first_pinyin::IntentClassifier::ShouldOfferCandidates(
               "port3000", true, code_first_pinyin::InputMode::Automatic),
           "adjacent digit is code-like", "automatic classifier");
    expect(!code_first_pinyin::IntentClassifier::ShouldOfferCandidates(
               "https://x", true, code_first_pinyin::InputMode::Automatic),
           "URL is code-like", "automatic classifier");
}

void test_manual_mode_keeps_valid_pinyin_but_not_invalid_text() {
    const auto engine = load_engine();

    expect(code_first_pinyin::IntentClassifier::ShouldOfferCandidates(
               "nihao", engine.CanParse("nihao"), code_first_pinyin::InputMode::Manual),
           "manual mode accepts valid pinyin", "manual classifier");
    expect(!code_first_pinyin::IntentClassifier::ShouldOfferCandidates(
               "notpinyin", engine.CanParse("notpinyin"), code_first_pinyin::InputMode::Manual),
           "manual mode rejects invalid pinyin", "manual classifier");
}

}  // namespace

int main() {
    test_known_phrase_ranks_first();
    test_invalid_reading_has_no_candidates();
    test_automatic_mode_rejects_code_shapes();
    test_manual_mode_keeps_valid_pinyin_but_not_invalid_text();

    if (failures == 0) {
        std::cout << "All pinyin-engine tests passed.\n";
        return EXIT_SUCCESS;
    }

    std::cerr << failures << " pinyin-engine test assertion(s) failed.\n";
    return EXIT_FAILURE;
}

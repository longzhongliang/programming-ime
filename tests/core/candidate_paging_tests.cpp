#include "core/candidate_paging.h"

#include <cstdlib>
#include <iostream>
#include <string_view>

namespace {

int failures = 0;

void expect(bool condition, std::string_view expression, std::string_view test_name) {
    if (!condition) {
        std::cerr << "FAIL " << test_name << ": " << expression << '\\n';
        ++failures;
    }
}

void test_boundaries_are_eaten_without_wrapping() {
    const code_first_pinyin::CandidatePageState first{0, false};
    const code_first_pinyin::CandidatePageState last{2, false};

    expect(code_first_pinyin::DecideCandidatePageKey(first, code_first_pinyin::CandidatePageKey::Previous, true).action ==
               code_first_pinyin::CandidatePageAction::Stay,
           "previous at first page stays and is eaten", "boundaries");
    expect(code_first_pinyin::DecideCandidatePageKey(last, code_first_pinyin::CandidatePageKey::Next, true).action ==
               code_first_pinyin::CandidatePageAction::Stay,
           "next at last page stays and is eaten", "boundaries");
}

void test_navigation_and_current_page_digit_mapping() {
    const code_first_pinyin::CandidatePageState middle{1, true};
    expect(code_first_pinyin::DecideCandidatePageKey(middle, code_first_pinyin::CandidatePageKey::Previous, true).action ==
               code_first_pinyin::CandidatePageAction::Previous,
           "previous is available away from first page", "navigation");
    expect(code_first_pinyin::DecideCandidatePageKey(middle, code_first_pinyin::CandidatePageKey::Next, true).action ==
               code_first_pinyin::CandidatePageAction::Next,
           "next follows a non-final page", "navigation");
    const auto selection = code_first_pinyin::DecideCandidatePageKey(
        middle, code_first_pinyin::CandidatePageKey::Digit5, true);
    expect(selection.action == code_first_pinyin::CandidatePageAction::Select && selection.candidate_index == 4,
           "digit maps within the current page", "navigation");
}

void test_inactive_candidate_keys_pass_through() {
    const code_first_pinyin::CandidatePageState state{0, true};
    expect(code_first_pinyin::DecideCandidatePageKey(state, code_first_pinyin::CandidatePageKey::Next, false).action ==
               code_first_pinyin::CandidatePageAction::PassThrough,
           "plus passes through with no active candidates", "pass through");
    expect(code_first_pinyin::DecideCandidatePageKey(state, code_first_pinyin::CandidatePageKey::Digit1, false).action ==
               code_first_pinyin::CandidatePageAction::PassThrough,
           "digit passes through with no active candidates", "pass through");
}

}  // namespace

int main() {
    test_boundaries_are_eaten_without_wrapping();
    test_navigation_and_current_page_digit_mapping();
    test_inactive_candidate_keys_pass_through();
    if (failures == 0) {
        std::cout << "All candidate-paging tests passed.\\n";
        return EXIT_SUCCESS;
    }
    return EXIT_FAILURE;
}

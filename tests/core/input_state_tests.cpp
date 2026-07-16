#include "core/input_state.h"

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

void test_letters_accumulate_and_request_candidates() {
    code_first_pinyin::InputState state;

    const auto first = state.Handle('n');
    const auto second = state.Handle('i');

    expect(first.action == code_first_pinyin::InputAction::RefreshCandidates,
           "first letter refreshes candidates", "letters");
    expect(second.action == code_first_pinyin::InputAction::RefreshCandidates,
           "second letter refreshes candidates", "letters");
    expect(state.pending_letters() == "ni", "letters are accumulated", "letters");
    expect(state.has_pending_candidates(), "candidate state is active", "letters");
}

void test_shift_and_caps_lock_resolve_windows_letter_case() {
    expect(code_first_pinyin::ResolveAsciiLetter('A', false, false) == 'a',
           "plain letter is lowercase", "letter case");
    expect(code_first_pinyin::ResolveAsciiLetter('A', true, false) == 'A',
           "Shift produces uppercase", "letter case");
    expect(code_first_pinyin::ResolveAsciiLetter('A', false, true) == 'A',
           "Caps Lock produces uppercase", "letter case");
    expect(code_first_pinyin::ResolveAsciiLetter('A', true, true) == 'a',
           "Shift reverses Caps Lock", "letter case");
}

void test_uppercase_starts_code_sequence_without_candidates() {
    code_first_pinyin::InputState state;

    const auto uppercase = state.Handle('N');

    expect(uppercase.action == code_first_pinyin::InputAction::PassThrough,
           "uppercase is treated as code", "uppercase code sequence");
    expect(state.pending_letters().empty(),
           "uppercase is excluded from Pinyin", "uppercase code sequence");
    expect(!state.has_pending_candidates(),
           "uppercase does not activate candidates", "uppercase code sequence");

    const auto suffix = state.Handle('i');
    expect(suffix.action == code_first_pinyin::InputAction::PassThrough,
           "lowercase suffix remains code", "uppercase code sequence");
    expect(!state.has_pending_candidates(),
           "lowercase code suffix cannot activate numeric replacement", "uppercase code sequence");

    const auto digit = state.Handle('1');
    expect(digit.action == code_first_pinyin::InputAction::PassThrough,
           "digit cannot replace an uppercase code sequence", "uppercase code sequence");
}

void test_escape_cancels_without_committing() {
    code_first_pinyin::InputState state;
    (void)state.Handle('n');

    const auto result = state.Handle('\x1b');

    expect(result.action == code_first_pinyin::InputAction::CancelCandidates,
           "escape cancels candidates", "escape");
    expect(state.pending_letters().empty(), "escape clears pending letters", "escape");
    expect(!state.has_pending_candidates(), "escape clears candidate state", "escape");
}

void test_code_symbol_passes_through_and_ends_candidates() {
    code_first_pinyin::InputState state;
    (void)state.Handle('n');

    const auto result = state.Handle('(');

    expect(result.action == code_first_pinyin::InputAction::PassThrough,
           "code symbol passes through", "symbol");
    expect(state.pending_letters().empty(), "code symbol clears pending letters", "symbol");
    expect(!state.has_pending_candidates(), "code symbol clears candidate state", "symbol");
}

void test_tab_is_never_intercepted() {
    code_first_pinyin::InputState state;
    (void)state.Handle('n');

    const auto result = state.Handle('\t');

    expect(result.action == code_first_pinyin::InputAction::PassThrough,
           "tab passes through to the IDE", "tab");
    expect(state.pending_letters().empty(), "tab clears stale candidate range", "tab");
    expect(!state.has_pending_candidates(), "tab clears stale candidate state", "tab");
}

void test_digit_selects_candidate_only_while_candidates_are_active() {
    code_first_pinyin::InputState state;
    (void)state.Handle('n');

    const auto selected = state.Handle('2');

    expect(selected.action == code_first_pinyin::InputAction::SelectCandidate,
           "digit selects an active candidate", "digit selection");
    expect(selected.candidate_index == 1, "digit maps to zero-based candidate index", "digit selection");
    expect(state.pending_letters().empty(), "selection clears pending letters", "digit selection");

    const auto literal = state.Handle('2');
    expect(literal.action == code_first_pinyin::InputAction::PassThrough,
           "digit passes through when no candidate is active", "digit selection");
}

}  // namespace

int main() {
    test_letters_accumulate_and_request_candidates();
    test_shift_and_caps_lock_resolve_windows_letter_case();
    test_uppercase_starts_code_sequence_without_candidates();
    test_escape_cancels_without_committing();
    test_code_symbol_passes_through_and_ends_candidates();
    test_tab_is_never_intercepted();
    test_digit_selects_candidate_only_while_candidates_are_active();

    if (failures == 0) {
        std::cout << "All input-state tests passed.\n";
        return EXIT_SUCCESS;
    }

    std::cerr << failures << " input-state test assertion(s) failed.\n";
    return EXIT_FAILURE;
}

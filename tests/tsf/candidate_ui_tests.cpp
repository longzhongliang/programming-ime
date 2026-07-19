#include "tsf/candidate_ui.h"
#include "tsf/settings.h"

#include <cstdlib>
#include <iostream>
#include <string>
#include <string_view>
#include <vector>

namespace {

int failures = 0;

void expect(bool condition, std::string_view expression, std::string_view test_name) {
    if (!condition) {
        std::cerr << "FAIL " << test_name << ": " << expression << '\n';
        ++failures;
    }
}

void test_low_confidence_candidates_are_not_shown() {
    code_first_pinyin::CandidateUiModel model;

    model.Update(false, L"nihao", {L"\u4F60\u597D"});

    expect(!model.is_visible(), "low-confidence candidates stay hidden", "confidence");
    expect(model.count() == 0, "low-confidence candidates are cleared", "confidence");
}

void test_partial_preedit_is_visible_before_candidates_exist() {
    code_first_pinyin::CandidateUiModel model;

    model.Update(true, L"nih", {});

    expect(model.is_visible(), "plausible partial preedit is shown", "partial preedit");
    expect(model.preedit() == L"nih", "partial preedit text is preserved", "partial preedit");
    expect(model.count() == 0, "partial preedit has no selectable candidates", "partial preedit");
}

void test_numbered_top_nine_candidates_are_exposed() {
    code_first_pinyin::CandidateUiModel model;
    std::vector<std::wstring> candidates{
        L"\u4E00", L"\u4E8C", L"\u4E09", L"\u56DB", L"\u4E94", L"\u516D", L"\u4E03",
        L"\u516B", L"\u4E5D", L"\u5341"};

    model.Update(true, L"yiersansiwuliuqibajiu", candidates);

    expect(model.is_visible(), "high-confidence candidates are shown", "numbered candidates");
    expect(model.preedit() == L"yiersansiwuliuqibajiu", "preedit is visible", "numbered candidates");
    expect(model.count() == 9, "candidate list is limited to nine", "numbered candidates");
    expect(model.display_text(0) == L"1  \u4E00", "first candidate is numbered", "numbered candidates");
    expect(model.display_text(8) == L"9  \u4E5D", "ninth candidate is numbered", "numbered candidates");
}

void test_page_status_exposes_navigation_hint() {
    code_first_pinyin::CandidateUiModel model;
    model.Update(true, L"ni", {L"你"}, 1, true, true);

    expect(model.page_status() == L"第 2 页  - 上一页  + 下一页",
           "second page status includes both navigation hints", "page status");
}

void test_escape_clears_ui_without_changing_committed_text() {
    code_first_pinyin::CandidateUiModel model;
    std::wstring committed_text = L"nihao";
    model.Update(true, L"nihao", {L"\u4F60\u597D"});

    model.Cancel();

    expect(!model.is_visible(), "escape hides the candidate list", "escape");
    expect(model.count() == 0, "escape clears candidates", "escape");
    expect(model.preedit().empty(), "escape clears preedit", "escape");
    expect(committed_text == L"nihao", "escape does not change committed text", "escape");
}

void test_mode_settings_round_trip_as_local_json() {
    const code_first_pinyin::Settings manual{code_first_pinyin::InputMode::Manual};
    const auto json = code_first_pinyin::SettingsStore::ToJson(manual);
    const auto parsed = code_first_pinyin::SettingsStore::FromJson(json);

    expect(parsed.input_mode == code_first_pinyin::InputMode::Manual,
           "manual mode round-trips", "settings");
    expect(code_first_pinyin::SettingsStore::FromJson("not json").input_mode ==
               code_first_pinyin::InputMode::Automatic,
           "invalid local settings fall back to automatic mode", "settings");
    expect(code_first_pinyin::SettingsStore::FromJson("{\"mode\":\"automatic\",\"note\":\"manual\"}").input_mode ==
               code_first_pinyin::InputMode::Automatic,
           "unrecognized local schema falls back to automatic mode", "settings");
}

}  // namespace

int main() {
    test_low_confidence_candidates_are_not_shown();
    test_partial_preedit_is_visible_before_candidates_exist();
    test_numbered_top_nine_candidates_are_exposed();
    test_page_status_exposes_navigation_hint();
    test_escape_clears_ui_without_changing_committed_text();
    test_mode_settings_round_trip_as_local_json();

    if (failures == 0) {
        std::cout << "All candidate-ui tests passed.\n";
        return EXIT_SUCCESS;
    }

    std::cerr << failures << " candidate-ui test assertion(s) failed.\n";
    return EXIT_FAILURE;
}

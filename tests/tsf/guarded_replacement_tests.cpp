#include "tsf/edit_session.h"

#include <cstdlib>
#include <iostream>
#include <string>
#include <string_view>

namespace {

int failures = 0;

void expect(bool condition, std::string_view expression, std::string_view test_name) {
    if (!condition) {
        std::cerr << "FAIL " << test_name << ": " << expression << '\n';
        ++failures;
    }
}

class FakeReplacementRange final : public code_first_pinyin::IReplacementRange {
public:
    explicit FakeReplacementRange(std::wstring text) : text_(std::move(text)) {}

    [[nodiscard]] std::wstring text() const override { return text_; }
    [[nodiscard]] bool is_caret_adjacent() const override { return caret_adjacent_; }

    bool replace_with(std::wstring_view replacement) override {
        ++replacement_attempts_;
        if (!replace_succeeds_) {
            return false;
        }
        text_ = replacement;
        return true;
    }

    void set_text(std::wstring text) { text_ = std::move(text); }
    void set_caret_adjacent(bool value) { caret_adjacent_ = value; }
    void set_replace_succeeds(bool value) { replace_succeeds_ = value; }
    [[nodiscard]] int replacement_attempts() const { return replacement_attempts_; }

private:
    std::wstring text_;
    bool caret_adjacent_{true};
    bool replace_succeeds_{true};
    int replacement_attempts_{0};
};

void test_matching_range_is_replaced() {
    FakeReplacementRange range(L"nihao");

    const auto replaced = code_first_pinyin::ReplaceIfUnchanged(range, L"nihao", L"你好");

    expect(replaced, "matching range is replaced", "matching range");
    expect(range.text() == L"你好", "candidate replaces pinyin", "matching range");
    expect(range.replacement_attempts() == 1, "replacement happens once", "matching range");
}

void test_text_change_rejects_without_deletion() {
    FakeReplacementRange range(L"nihao");
    range.set_text(L"nihaox");

    const auto replaced = code_first_pinyin::ReplaceIfUnchanged(range, L"nihao", L"你好");

    expect(!replaced, "changed text is rejected", "text changed");
    expect(range.text() == L"nihaox", "changed text is retained", "text changed");
    expect(range.replacement_attempts() == 0, "replacement is never attempted", "text changed");
}

void test_caret_change_rejects_without_deletion() {
    FakeReplacementRange range(L"nihao");
    range.set_caret_adjacent(false);

    const auto replaced = code_first_pinyin::ReplaceIfUnchanged(range, L"nihao", L"你好");

    expect(!replaced, "moved caret is rejected", "caret changed");
    expect(range.text() == L"nihao", "pinyin is retained", "caret changed");
    expect(range.replacement_attempts() == 0, "replacement is never attempted", "caret changed");
}

void test_editor_rejection_leaves_text_unchanged() {
    FakeReplacementRange range(L"nihao");
    range.set_replace_succeeds(false);

    const auto replaced = code_first_pinyin::ReplaceIfUnchanged(range, L"nihao", L"你好");

    expect(!replaced, "editor rejection is reported", "editor rejection");
    expect(range.text() == L"nihao", "pinyin is retained", "editor rejection");
    expect(range.replacement_attempts() == 1, "one guarded replace attempt", "editor rejection");
}

void test_uppercase_code_range_rejects_lowercase_suffix_replacement() {
    FakeReplacementRange range(L"Nih");

    const auto replaced = code_first_pinyin::ReplaceIfUnchanged(range, L"ih", L"已");

    expect(!replaced, "mixed-case protected text is rejected", "uppercase code range");
    expect(range.text() == L"Nih", "uppercase code text is retained", "uppercase code range");
    expect(range.replacement_attempts() == 0,
           "mismatched uppercase range is never modified", "uppercase code range");
}

}  // namespace

int main() {
    test_matching_range_is_replaced();
    test_text_change_rejects_without_deletion();
    test_caret_change_rejects_without_deletion();
    test_editor_rejection_leaves_text_unchanged();
    test_uppercase_code_range_rejects_lowercase_suffix_replacement();

    if (failures == 0) {
        std::cout << "All guarded-replacement tests passed.\n";
        return EXIT_SUCCESS;
    }

    std::cerr << failures << " guarded-replacement test assertion(s) failed.\n";
    return EXIT_FAILURE;
}

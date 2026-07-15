#include "tsf/candidate_window.h"

#include <windows.h>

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

void test_popup_has_an_independent_visible_window() {
    code_first_pinyin::CandidateWindow window;
    expect(window.WaitUntilReady(2000), "worker creates a real HWND", "window lifecycle");

    const auto handle = window.window_handle_for_test();
    expect(handle != nullptr && IsWindow(handle), "candidate HWND exists", "window lifecycle");
    if (handle != nullptr) {
        const auto owner_thread = GetWindowThreadProcessId(handle, nullptr);
        expect(owner_thread != 0 && owner_thread != GetCurrentThreadId(),
               "candidate HWND belongs to a dedicated thread", "window lifecycle");
    }

    code_first_pinyin::CandidateWindowModel model;
    model.Update(true, L"nihao", {L"\u4F60\u597D", L"\u4F60\u53F7", L"\u62DF\u597D"});
    const code_first_pinyin::CandidateWindowAnchor anchor{
        RECT{240, 180, 320, 204}, nullptr, true};
    window.Show(model, anchor);

    expect(window.WaitUntilVisible(true, 2000), "popup becomes visible", "window lifecycle");
    RECT popup{};
    if (handle != nullptr && GetWindowRect(handle, &popup)) {
        expect(popup.right - popup.left > popup.bottom - popup.top,
               "candidate popup uses a horizontal layout", "window lifecycle");
    } else {
        expect(false, "visible popup rectangle is available", "window lifecycle");
    }

    window.Hide();
    expect(window.WaitUntilVisible(false, 2000), "popup hides on request", "window lifecycle");
}

}  // namespace

int main() {
    test_popup_has_an_independent_visible_window();
    if (failures == 0) {
        std::cout << "All candidate-window tests passed.\n";
        return EXIT_SUCCESS;
    }
    std::cerr << failures << " candidate-window assertion(s) failed.\n";
    return EXIT_FAILURE;
}

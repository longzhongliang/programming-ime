#include "tsf/candidate_window.h"

#include <windows.h>

#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <thread>

int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR command_line, int) {
    const int requested_duration = command_line == nullptr ? 0 : _wtoi(command_line);
    const int duration_ms = requested_duration > 0
                                ? (std::max)(requested_duration, 1000)
                                : 8000;

    code_first_pinyin::CandidateWindowModel model;
    model.Update(true, L"nihao",
                 {L"\u4F60\u597D", L"\u4F60\u53F7", L"\u62DF\u597D", L"\u6CE5\u8C6A",
                  L"\u5C3C\u597D", L"\u9006\u53F7", L"\u4F60\u597D\u554A", L"\u4F60\u597D\u5417",
                  L"\u4F60\u597D\u7684"});

    POINT cursor{};
    (void)GetCursorPos(&cursor);
    const code_first_pinyin::CandidateWindowAnchor anchor{
        RECT{cursor.x, cursor.y, cursor.x + 80, cursor.y + 24}, nullptr, true};

    code_first_pinyin::CandidateWindow window;
    if (!window.WaitUntilReady(2000)) {
        return EXIT_FAILURE;
    }
    window.Show(model, anchor);
    if (!window.WaitUntilVisible(true, 2000)) {
        return EXIT_FAILURE;
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(duration_ms));
    window.Hide();
    (void)window.WaitUntilVisible(false, 2000);
    return EXIT_SUCCESS;
}

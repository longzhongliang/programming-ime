#pragma once

#include <windows.h>

#include <cstddef>
#include <string>
#include <vector>

namespace code_first_pinyin {

class CandidateWindowModel {
public:
    void Update(bool high_confidence,
                std::wstring preedit,
                const std::vector<std::wstring>& candidates);
    void Cancel();

    [[nodiscard]] bool is_visible() const noexcept;
    [[nodiscard]] std::size_t count() const noexcept;
    [[nodiscard]] const std::wstring& preedit() const noexcept;
    [[nodiscard]] std::wstring display_text(std::size_t index) const;

private:
    std::wstring preedit_;
    std::vector<std::wstring> candidates_;
    bool visible_{false};
};

class CandidateWindow {
public:
    CandidateWindow() = default;
    ~CandidateWindow();

    CandidateWindow(const CandidateWindow&) = delete;
    CandidateWindow& operator=(const CandidateWindow&) = delete;

    void Show(const CandidateWindowModel& model);
    void Hide();

    static LRESULT CALLBACK WindowProcedure(HWND window, UINT message, WPARAM wparam, LPARAM lparam);

private:
    bool EnsureCreated();
    void Paint();
    void PositionAndResize();

    HWND window_{};
    HFONT font_{};
    const CandidateWindowModel* model_{};
};

}  // namespace code_first_pinyin

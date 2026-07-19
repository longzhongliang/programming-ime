#pragma once

#include <windows.h>

#include <condition_variable>
#include <cstddef>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace code_first_pinyin {

class CandidateWindowModel {
public:
    void Update(bool show_preedit,
                std::wstring preedit,
                const std::vector<std::wstring>& candidates,
                std::size_t current_page = 0,
                bool has_previous = false,
                bool has_next = false);
    void Cancel();

    [[nodiscard]] bool is_visible() const noexcept;
    [[nodiscard]] std::size_t count() const noexcept;
    [[nodiscard]] const std::wstring& preedit() const noexcept;
    [[nodiscard]] const std::wstring& candidate_text(std::size_t index) const;
    [[nodiscard]] std::wstring display_text(std::size_t index) const;
    [[nodiscard]] const std::wstring& page_status() const noexcept;

private:
    std::wstring preedit_;
    std::vector<std::wstring> candidates_;
    std::wstring page_status_;
    bool visible_{false};
};

struct CandidateWindowAnchor {
    RECT text_rect{};
    HWND owner{};
    bool valid{false};
};

// Owns a non-activating popup and all of its GDI resources on an independent
// message-loop thread. TSF callers only post immutable snapshots.
class CandidateWindow {
public:
    CandidateWindow();
    ~CandidateWindow();

    CandidateWindow(const CandidateWindow&) = delete;
    CandidateWindow& operator=(const CandidateWindow&) = delete;

    void Show(const CandidateWindowModel& model,
              CandidateWindowAnchor anchor = {});
    void Hide();

    [[nodiscard]] bool WaitUntilReady(DWORD timeout_ms) const;
    [[nodiscard]] bool WaitUntilVisible(bool visible, DWORD timeout_ms) const;
    [[nodiscard]] HWND window_handle_for_test() const;

    static LRESULT CALLBACK WindowProcedure(HWND window, UINT message, WPARAM wparam, LPARAM lparam);

private:
    struct Snapshot;

    void ThreadMain();
    void ApplySnapshot(std::unique_ptr<Snapshot> snapshot);
    void Paint();
    void PositionAndResize();
    void CreateFonts();
    void DestroyFonts();
    void SetVisibleState(bool visible);

    std::thread ui_thread_;
    mutable std::mutex state_mutex_;
    mutable std::condition_variable state_changed_;
    HWND window_{};
    DWORD window_thread_id_{};
    bool ready_{false};
    bool failed_{false};
    bool visible_{false};

    // Accessed only on ui_thread_.
    HFONT preedit_font_{};
    HFONT candidate_font_{};
    CandidateWindowModel model_;
    CandidateWindowAnchor anchor_{};
};

}  // namespace code_first_pinyin

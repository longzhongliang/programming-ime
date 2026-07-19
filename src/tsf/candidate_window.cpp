#include "tsf/candidate_window.h"

#include <algorithm>
#include <chrono>
#include <memory>
#include <new>
#include <utility>

namespace code_first_pinyin {

namespace {

constexpr std::size_t kMaximumCandidates = 9;
constexpr wchar_t kWindowClassName[] = L"CodeFirstPinyinCandidateWindowV3";
constexpr UINT kUpdateMessage = WM_APP + 0x41;
constexpr UINT kHideMessage = WM_APP + 0x42;
constexpr UINT kStopMessage = WM_APP + 0x43;
constexpr int kOuterPadding = 9;
constexpr int kRowGap = 4;
constexpr int kCandidateGap = 18;
constexpr int kMinimumWidth = 220;
constexpr int kScreenMargin = 8;
constexpr int kAnchorGap = 4;

HINSTANCE CurrentModule() {
    HMODULE module = nullptr;
    if (GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
                              GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                          reinterpret_cast<LPCWSTR>(&CandidateWindow::WindowProcedure), &module)) {
        return module;
    }
    return GetModuleHandleW(nullptr);
}

bool EnsureWindowClass(HINSTANCE module) {
    WNDCLASSEXW existing{};
    existing.cbSize = sizeof(existing);
    if (GetClassInfoExW(module, kWindowClassName, &existing)) {
        return true;
    }

    WNDCLASSEXW window_class{};
    window_class.cbSize = sizeof(window_class);
    window_class.style = CS_DROPSHADOW | CS_HREDRAW | CS_VREDRAW;
    window_class.lpfnWndProc = CandidateWindow::WindowProcedure;
    window_class.hInstance = module;
    window_class.hCursor = LoadCursorW(nullptr, MAKEINTRESOURCEW(32512));
    window_class.lpszClassName = kWindowClassName;
    SetLastError(ERROR_SUCCESS);
    return RegisterClassExW(&window_class) != 0 || GetLastError() == ERROR_CLASS_ALREADY_EXISTS;
}

POINT FallbackOrigin() {
    const auto foreground = GetForegroundWindow();
    const auto foreground_thread = foreground == nullptr
                                       ? 0
                                       : GetWindowThreadProcessId(foreground, nullptr);
    GUITHREADINFO info{sizeof(info)};
    if (GetGUIThreadInfo(foreground_thread, &info) && info.hwndCaret != nullptr) {
        POINT origin{info.rcCaret.left, info.rcCaret.bottom};
        if (ClientToScreen(info.hwndCaret, &origin)) {
            origin.y += kAnchorGap;
            return origin;
        }
    }

    POINT origin{};
    (void)GetCursorPos(&origin);
    origin.y += 20;
    return origin;
}

int TextWidth(HDC dc, const std::wstring& text) {
    SIZE size{};
    if (dc != nullptr && !text.empty() &&
        GetTextExtentPoint32W(dc, text.data(), static_cast<int>(text.size()), &size)) {
        return size.cx;
    }
    return 0;
}

int FontHeight(HDC dc) {
    TEXTMETRICW metrics{};
    return dc != nullptr && GetTextMetricsW(dc, &metrics) ? metrics.tmHeight : 16;
}

}  // namespace

struct CandidateWindow::Snapshot {
    CandidateWindowModel model;
    CandidateWindowAnchor anchor;
};

void CandidateWindowModel::Update(bool show_preedit,
                                  std::wstring preedit,
                                  const std::vector<std::wstring>& candidates,
                                  std::size_t current_page,
                                  bool has_previous,
                                  bool has_next) {
    preedit_.clear();
    candidates_.clear();
    page_status_.clear();
    if (!show_preedit || preedit.empty()) {
        visible_ = false;
        return;
    }

    const auto count = (std::min)(candidates.size(), kMaximumCandidates);
    preedit_ = std::move(preedit);
    candidates_.insert(candidates_.end(), candidates.begin(), candidates.begin() + count);
    page_status_ = L"第 " + std::to_wstring(current_page + 1) + L" 页";
    if (has_previous) {
        page_status_ += L"  - 上一页";
    }
    if (has_next) {
        page_status_ += L"  + 下一页";
    }
    visible_ = true;
}

void CandidateWindowModel::Cancel() {
    preedit_.clear();
    candidates_.clear();
    page_status_.clear();
    visible_ = false;
}

bool CandidateWindowModel::is_visible() const noexcept {
    return visible_;
}

std::size_t CandidateWindowModel::count() const noexcept {
    return candidates_.size();
}

const std::wstring& CandidateWindowModel::preedit() const noexcept {
    return preedit_;
}

const std::wstring& CandidateWindowModel::candidate_text(std::size_t index) const {
    static const std::wstring empty;
    return index < candidates_.size() ? candidates_[index] : empty;
}

std::wstring CandidateWindowModel::display_text(std::size_t index) const {
    if (index >= candidates_.size()) {
        return {};
    }
    return std::to_wstring(index + 1) + L"  " + candidates_[index];
}

const std::wstring& CandidateWindowModel::page_status() const noexcept {
    return page_status_;
}

CandidateWindow::CandidateWindow() {
    try {
        ui_thread_ = std::thread(&CandidateWindow::ThreadMain, this);
    } catch (...) {
        std::lock_guard lock(state_mutex_);
        ready_ = true;
        failed_ = true;
    }
}

CandidateWindow::~CandidateWindow() {
    HWND window = nullptr;
    DWORD thread_id = 0;
    {
        std::lock_guard lock(state_mutex_);
        window = window_;
        thread_id = window_thread_id_;
    }
    if (window != nullptr) {
        (void)PostMessageW(window, kStopMessage, 0, 0);
    } else if (thread_id != 0) {
        (void)PostThreadMessageW(thread_id, WM_QUIT, 0, 0);
    }
    if (ui_thread_.joinable()) {
        ui_thread_.join();
    }
}

void CandidateWindow::Show(const CandidateWindowModel& model, CandidateWindowAnchor anchor) {
    if (!model.is_visible()) {
        Hide();
        return;
    }
    if (!WaitUntilReady(2000)) {
        return;
    }

    auto* snapshot = new (std::nothrow) Snapshot{model, anchor};
    if (snapshot == nullptr) {
        return;
    }
    const auto window = window_handle_for_test();
    if (window == nullptr || !PostMessageW(window, kUpdateMessage, 0,
                                            reinterpret_cast<LPARAM>(snapshot))) {
        delete snapshot;
    }
}

void CandidateWindow::Hide() {
    if (!WaitUntilReady(2000)) {
        return;
    }
    const auto window = window_handle_for_test();
    if (window != nullptr) {
        (void)PostMessageW(window, kHideMessage, 0, 0);
    }
}

bool CandidateWindow::WaitUntilReady(DWORD timeout_ms) const {
    std::unique_lock lock(state_mutex_);
    const auto ready = state_changed_.wait_for(
        lock, std::chrono::milliseconds(timeout_ms), [&] { return ready_; });
    return ready && !failed_ && window_ != nullptr;
}

bool CandidateWindow::WaitUntilVisible(bool visible, DWORD timeout_ms) const {
    std::unique_lock lock(state_mutex_);
    return state_changed_.wait_for(lock, std::chrono::milliseconds(timeout_ms), [&] {
        return ready_ && !failed_ && visible_ == visible;
    });
}

HWND CandidateWindow::window_handle_for_test() const {
    std::lock_guard lock(state_mutex_);
    return window_;
}

LRESULT CALLBACK CandidateWindow::WindowProcedure(HWND window,
                                                   UINT message,
                                                   WPARAM wparam,
                                                   LPARAM lparam) {
    CandidateWindow* self = reinterpret_cast<CandidateWindow*>(GetWindowLongPtrW(window, GWLP_USERDATA));
    if (message == WM_NCCREATE) {
        const auto* create = reinterpret_cast<const CREATESTRUCTW*>(lparam);
        self = static_cast<CandidateWindow*>(create->lpCreateParams);
        SetWindowLongPtrW(window, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
    }
    if (self == nullptr) {
        return DefWindowProcW(window, message, wparam, lparam);
    }

    switch (message) {
        case kUpdateMessage:
            self->ApplySnapshot(std::unique_ptr<Snapshot>(
                reinterpret_cast<Snapshot*>(lparam)));
            return 0;
        case kHideMessage:
            ShowWindow(window, SW_HIDE);
            self->SetVisibleState(false);
            return 0;
        case kStopMessage:
            DestroyWindow(window);
            return 0;
        case WM_PAINT:
            self->Paint();
            return 0;
        case WM_ERASEBKGND:
            return 1;
        case WM_MOUSEACTIVATE:
            return MA_NOACTIVATE;
        case WM_NCHITTEST:
            return HTTRANSPARENT;
        case WM_DPICHANGED:
            self->CreateFonts();
            self->PositionAndResize();
            return 0;
        case WM_DESTROY:
            self->SetVisibleState(false);
            PostQuitMessage(0);
            return 0;
        default:
            return DefWindowProcW(window, message, wparam, lparam);
    }
}

void CandidateWindow::ThreadMain() {
    const auto thread_id = GetCurrentThreadId();
    MSG initial_message{};
    (void)PeekMessageW(&initial_message, nullptr, WM_USER, WM_USER, PM_NOREMOVE);

    const auto module = CurrentModule();
    HWND created_window = nullptr;
    if (EnsureWindowClass(module)) {
        created_window = CreateWindowExW(
            WS_EX_NOACTIVATE | WS_EX_TOPMOST | WS_EX_TOOLWINDOW,
            kWindowClassName, L"Code-First Pinyin candidates", WS_POPUP,
            0, 0, 0, 0, nullptr, nullptr, module, this);
    }

    {
        std::lock_guard lock(state_mutex_);
        window_thread_id_ = thread_id;
        window_ = created_window;
        failed_ = created_window == nullptr;
        ready_ = true;
    }
    state_changed_.notify_all();
    if (created_window == nullptr) {
        return;
    }

    CreateFonts();
    MSG message{};
    while (GetMessageW(&message, nullptr, 0, 0) > 0) {
        TranslateMessage(&message);
        DispatchMessageW(&message);
    }
    DestroyFonts();
    {
        std::lock_guard lock(state_mutex_);
        window_ = nullptr;
        window_thread_id_ = 0;
        visible_ = false;
    }
    state_changed_.notify_all();
}

void CandidateWindow::ApplySnapshot(std::unique_ptr<Snapshot> snapshot) {
    if (snapshot == nullptr || !snapshot->model.is_visible()) {
        ShowWindow(window_, SW_HIDE);
        SetVisibleState(false);
        return;
    }
    model_ = std::move(snapshot->model);
    anchor_ = snapshot->anchor;
    if (anchor_.owner != nullptr && IsWindow(anchor_.owner)) {
        SetWindowLongPtrW(window_, GWLP_HWNDPARENT,
                          reinterpret_cast<LONG_PTR>(anchor_.owner));
    }
    PositionAndResize();
    RedrawWindow(window_, nullptr, nullptr,
                 RDW_INVALIDATE | RDW_UPDATENOW | RDW_ALLCHILDREN);
    SetVisibleState(IsWindowVisible(window_) != FALSE);
}

void CandidateWindow::Paint() {
    PAINTSTRUCT paint{};
    HDC dc = BeginPaint(window_, &paint);
    if (dc == nullptr) {
        return;
    }

    RECT client{};
    GetClientRect(window_, &client);
    HBRUSH background = CreateSolidBrush(RGB(250, 250, 250));
    FillRect(dc, &client, background);
    DeleteObject(background);
    HBRUSH border = CreateSolidBrush(RGB(195, 198, 203));
    FrameRect(dc, &client, border);
    DeleteObject(border);

    SetBkMode(dc, TRANSPARENT);
    const auto old_font = SelectObject(dc, preedit_font_);
    const auto preedit_height = FontHeight(dc);
    SetTextColor(dc, RGB(0, 103, 192));
    RECT preedit_line{kOuterPadding, kOuterPadding - 1,
                      client.right - kOuterPadding, kOuterPadding + preedit_height + 1};
    DrawTextW(dc, model_.preedit().c_str(), -1, &preedit_line,
              DT_LEFT | DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX | DT_END_ELLIPSIS);

    SelectObject(dc, candidate_font_);
    const auto candidate_height = FontHeight(dc);
    const int candidate_top = kOuterPadding + preedit_height + kRowGap;
    int left = kOuterPadding;
    for (std::size_t index = 0; index < model_.count() && left < client.right - kOuterPadding; ++index) {
        const auto number = std::to_wstring(index + 1) + L" ";
        const auto& candidate = model_.candidate_text(index);
        const auto number_width = TextWidth(dc, number);
        const auto candidate_width = TextWidth(dc, candidate);

        SetTextColor(dc, RGB(0, 103, 192));
        RECT number_rect{left, candidate_top, left + number_width,
                         candidate_top + candidate_height + 2};
        DrawTextW(dc, number.c_str(), -1, &number_rect,
                  DT_LEFT | DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX);
        left += number_width;

        SetTextColor(dc, RGB(32, 33, 36));
        RECT candidate_rect{left, candidate_top,
                            (std::min)(left + candidate_width,
                                       static_cast<int>(client.right) - kOuterPadding),
                            candidate_top + candidate_height + 2};
        DrawTextW(dc, candidate.c_str(), -1, &candidate_rect,
                  DT_LEFT | DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX | DT_END_ELLIPSIS);
        left += candidate_width + kCandidateGap;
    }
    const int footer_top = candidate_top + candidate_height + kRowGap;
    SetTextColor(dc, RGB(96, 98, 102));
    RECT footer_rect{kOuterPadding, footer_top, client.right - kOuterPadding,
                     footer_top + candidate_height + 2};
    DrawTextW(dc, model_.page_status().c_str(), -1, &footer_rect,
              DT_LEFT | DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX | DT_END_ELLIPSIS);
    SelectObject(dc, old_font);
    EndPaint(window_, &paint);
}

void CandidateWindow::PositionAndResize() {
    if (window_ == nullptr || !model_.is_visible()) {
        return;
    }

    POINT origin = FallbackOrigin();
    if (anchor_.valid) {
        origin = POINT{anchor_.text_rect.left, anchor_.text_rect.bottom + kAnchorGap};
    }

    MONITORINFO monitor{sizeof(monitor)};
    const auto monitor_handle = anchor_.valid
                                    ? MonitorFromRect(&anchor_.text_rect, MONITOR_DEFAULTTONEAREST)
                                    : MonitorFromPoint(origin, MONITOR_DEFAULTTONEAREST);
    if (!GetMonitorInfoW(monitor_handle, &monitor)) {
        monitor.rcWork = RECT{0, 0, GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN)};
    }

    HDC dc = GetDC(window_);
    int preedit_height = 16;
    int candidate_height = 18;
    int width = kMinimumWidth;
    if (dc != nullptr) {
        const auto old_font = SelectObject(dc, preedit_font_);
        preedit_height = FontHeight(dc);
        width = (std::max)(width, TextWidth(dc, model_.preedit()) + 2 * kOuterPadding);
        SelectObject(dc, candidate_font_);
        candidate_height = FontHeight(dc);
        int candidate_width = 2 * kOuterPadding;
        for (std::size_t index = 0; index < model_.count(); ++index) {
            candidate_width += TextWidth(dc, std::to_wstring(index + 1) + L" ");
            candidate_width += TextWidth(dc, model_.candidate_text(index));
            if (index + 1 < model_.count()) {
                candidate_width += kCandidateGap;
            }
        }
        width = (std::max)(width, candidate_width);
        width = (std::max)(width, TextWidth(dc, model_.page_status()) + 2 * kOuterPadding);
        SelectObject(dc, old_font);
        ReleaseDC(window_, dc);
    }
    const int work_left = static_cast<int>(monitor.rcWork.left);
    const int work_top = static_cast<int>(monitor.rcWork.top);
    const int work_right = static_cast<int>(monitor.rcWork.right);
    const int work_bottom = static_cast<int>(monitor.rcWork.bottom);
    const int maximum_width =
        (std::max)(kMinimumWidth, work_right - work_left - 2 * kScreenMargin);
    width = (std::min)(width, maximum_width);
    const int height = 2 * kOuterPadding + preedit_height + 2 * kRowGap + 2 * candidate_height + 2;

    int left = (std::max)(work_left + kScreenMargin,
                          (std::min)(static_cast<int>(origin.x), work_right - kScreenMargin - width));
    int top = static_cast<int>(origin.y);
    if (anchor_.valid && top + height > work_bottom - kScreenMargin) {
        top = static_cast<int>(anchor_.text_rect.top) - kAnchorGap - height;
    }
    top = (std::max)(work_top + kScreenMargin,
                     (std::min)(top, work_bottom - kScreenMargin - height));

    SetWindowPos(window_, HWND_TOPMOST, left, top, width, height,
                 SWP_NOACTIVATE | SWP_SHOWWINDOW);
}

void CandidateWindow::CreateFonts() {
    DestroyFonts();
    const auto dpi = window_ == nullptr ? 96U : GetDpiForWindow(window_);
    preedit_font_ = CreateFontW(-MulDiv(13, static_cast<int>(dpi), 96), 0, 0, 0,
                                FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                                OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                                DEFAULT_PITCH | FF_DONTCARE, L"Segoe UI");
    candidate_font_ = CreateFontW(-MulDiv(16, static_cast<int>(dpi), 96), 0, 0, 0,
                                  FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                                  OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                                  DEFAULT_PITCH | FF_DONTCARE, L"Microsoft YaHei UI");
}

void CandidateWindow::DestroyFonts() {
    if (preedit_font_ != nullptr) {
        DeleteObject(preedit_font_);
        preedit_font_ = nullptr;
    }
    if (candidate_font_ != nullptr) {
        DeleteObject(candidate_font_);
        candidate_font_ = nullptr;
    }
}

void CandidateWindow::SetVisibleState(bool visible) {
    {
        std::lock_guard lock(state_mutex_);
        visible_ = visible;
    }
    state_changed_.notify_all();
}

}  // namespace code_first_pinyin

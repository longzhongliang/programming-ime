#include "tsf/candidate_window.h"

#include <algorithm>

namespace code_first_pinyin {

namespace {

constexpr std::size_t kMaximumCandidates = 9;
constexpr wchar_t kWindowClassName[] = L"CodeFirstPinyinCandidateWindow";
constexpr int kPadding = 10;
constexpr int kLinePadding = 4;

bool EnsureWindowClass() {
    static const bool registered = [] {
        WNDCLASSEXW window_class{};
        window_class.cbSize = sizeof(window_class);
        window_class.lpfnWndProc = CandidateWindow::WindowProcedure;
        window_class.hInstance = GetModuleHandleW(nullptr);
        window_class.hCursor = LoadCursorW(nullptr, MAKEINTRESOURCEW(32512));
        window_class.lpszClassName = kWindowClassName;
        SetLastError(ERROR_SUCCESS);
        return RegisterClassExW(&window_class) != 0 || GetLastError() == ERROR_CLASS_ALREADY_EXISTS;
    }();
    return registered;
}

POINT CandidateOrigin() {
    GUITHREADINFO info{sizeof(info)};
    if (GetGUIThreadInfo(0, &info) && info.hwndCaret != nullptr) {
        POINT origin{info.rcCaret.left, info.rcCaret.bottom};
        if (ClientToScreen(info.hwndCaret, &origin)) {
            origin.y += 4;
            return origin;
        }
    }
    POINT origin{};
    (void)GetCursorPos(&origin);
    origin.y += 20;
    return origin;
}

}  // namespace

void CandidateWindowModel::Update(bool high_confidence,
                                  std::wstring preedit,
                                  const std::vector<std::wstring>& candidates) {
    preedit_.clear();
    candidates_.clear();
    if (!high_confidence) {
        visible_ = false;
        return;
    }

    const auto count = (std::min)(candidates.size(), kMaximumCandidates);
    preedit_ = std::move(preedit);
    candidates_.insert(candidates_.end(), candidates.begin(), candidates.begin() + count);
    visible_ = !preedit_.empty() && !candidates_.empty();
}

void CandidateWindowModel::Cancel() {
    preedit_.clear();
    candidates_.clear();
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

std::wstring CandidateWindowModel::display_text(std::size_t index) const {
    if (index >= candidates_.size()) {
        return {};
    }
    return std::to_wstring(index + 1) + L". " + candidates_[index];
}

CandidateWindow::~CandidateWindow() {
    if (window_ != nullptr) {
        DestroyWindow(window_);
    }
    if (font_ != nullptr) {
        DeleteObject(font_);
    }
}

void CandidateWindow::Show(const CandidateWindowModel& model) {
    model_ = &model;
    if (!model.is_visible() || !EnsureCreated()) {
        Hide();
        return;
    }
    PositionAndResize();
    InvalidateRect(window_, nullptr, FALSE);
    UpdateWindow(window_);
}

void CandidateWindow::Hide() {
    model_ = nullptr;
    if (window_ != nullptr) {
        ShowWindow(window_, SW_HIDE);
    }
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
    if (self != nullptr) {
        if (message == WM_PAINT) {
            self->Paint();
            return 0;
        }
        if (message == WM_ERASEBKGND) {
            return 1;
        }
        if (message == WM_MOUSEACTIVATE) {
            return MA_NOACTIVATE;
        }
    }
    return DefWindowProcW(window, message, wparam, lparam);
}

bool CandidateWindow::EnsureCreated() {
    if (window_ != nullptr) {
        return true;
    }
    if (!EnsureWindowClass()) {
        return false;
    }
    window_ = CreateWindowExW(WS_EX_NOACTIVATE | WS_EX_TOPMOST | WS_EX_TOOLWINDOW,
                              kWindowClassName, L"", WS_POPUP, 0, 0, 0, 0, nullptr,
                              nullptr, GetModuleHandleW(nullptr), this);
    if (window_ == nullptr) {
        return false;
    }

    HDC dc = GetDC(window_);
    const auto dpi = dc == nullptr ? 96 : GetDeviceCaps(dc, LOGPIXELSY);
    if (dc != nullptr) {
        ReleaseDC(window_, dc);
    }
    font_ = CreateFontW(-MulDiv(14, dpi, 72), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                        CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, L"Segoe UI");
    return true;
}

void CandidateWindow::Paint() {
    PAINTSTRUCT paint{};
    HDC dc = BeginPaint(window_, &paint);
    if (dc == nullptr) {
        return;
    }

    RECT client{};
    GetClientRect(window_, &client);
    HBRUSH background = CreateSolidBrush(RGB(32, 33, 36));
    FillRect(dc, &client, background);
    DeleteObject(background);

    const auto old_font = font_ == nullptr ? nullptr : SelectObject(dc, font_);
    SetBkMode(dc, TRANSPARENT);
    int top = kPadding;
    if (model_ != nullptr) {
        SetTextColor(dc, RGB(158, 206, 255));
        RECT line{kPadding, top, client.right - kPadding, client.bottom};
        DrawTextW(dc, model_->preedit().c_str(), -1, &line, DT_LEFT | DT_SINGLELINE | DT_NOPREFIX);

        TEXTMETRICW metrics{};
        GetTextMetricsW(dc, &metrics);
        top += metrics.tmHeight + kLinePadding + 2;
        SetTextColor(dc, RGB(245, 245, 245));
        for (std::size_t index = 0; index < model_->count(); ++index) {
            const auto text = model_->display_text(index);
            RECT row{kPadding, top, client.right - kPadding, client.bottom};
            DrawTextW(dc, text.c_str(), -1, &row, DT_LEFT | DT_SINGLELINE | DT_NOPREFIX);
            top += metrics.tmHeight + kLinePadding;
        }
    }
    if (old_font != nullptr) {
        SelectObject(dc, old_font);
    }
    EndPaint(window_, &paint);
}

void CandidateWindow::PositionAndResize() {
    if (model_ == nullptr || window_ == nullptr) {
        return;
    }
    HDC dc = GetDC(window_);
    const auto old_font = dc != nullptr && font_ != nullptr ? SelectObject(dc, font_) : nullptr;
    TEXTMETRICW metrics{};
    if (dc != nullptr) {
        GetTextMetricsW(dc, &metrics);
    }
    int width = 220;
    const auto measure = [&](const std::wstring& text) {
        SIZE size{};
        if (dc != nullptr && GetTextExtentPoint32W(dc, text.c_str(), static_cast<int>(text.size()), &size)) {
            const int measured_width = static_cast<int>(size.cx) + 2 * kPadding;
            if (measured_width > width) {
                width = measured_width;
            }
        }
    };
    measure(model_->preedit());
    for (std::size_t index = 0; index < model_->count(); ++index) {
        measure(model_->display_text(index));
    }
    if (old_font != nullptr) {
        SelectObject(dc, old_font);
    }
    if (dc != nullptr) {
        ReleaseDC(window_, dc);
    }
    const auto line_height = (std::max)(static_cast<int>(metrics.tmHeight), 18) + kLinePadding;
    const auto height = static_cast<int>((model_->count() + 1) * line_height + 2 * kPadding + 2);

    auto origin = CandidateOrigin();
    MONITORINFO monitor{sizeof(monitor)};
    if (GetMonitorInfoW(MonitorFromPoint(origin, MONITOR_DEFAULTTONEAREST), &monitor)) {
        origin.x = (std::max)(monitor.rcWork.left, (std::min)(origin.x, monitor.rcWork.right - width));
        origin.y = (std::max)(monitor.rcWork.top, (std::min)(origin.y, monitor.rcWork.bottom - height));
    }
    SetWindowPos(window_, HWND_TOPMOST, origin.x, origin.y, width, height,
                 SWP_NOACTIVATE | SWP_SHOWWINDOW);
}

}  // namespace code_first_pinyin

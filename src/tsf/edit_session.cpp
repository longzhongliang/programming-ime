#include "tsf/edit_session.h"

#include <array>
#include <atomic>
#include <utility>

namespace code_first_pinyin {

bool ReplaceIfUnchanged(IReplacementRange& range,
                        std::wstring_view expected_pinyin,
                        std::wstring_view candidate) {
    if (expected_pinyin.empty() || candidate.empty()) {
        return false;
    }

    if (range.text() != expected_pinyin || !range.is_caret_adjacent()) {
        return false;
    }

    return range.replace_with(candidate);
}

#ifdef _WIN32

namespace {

class EditSessionBase : public ITfEditSession {
public:
    explicit EditSessionBase(ITfContext* context) : context_(context) {
        context_->AddRef();
    }

    virtual ~EditSessionBase() { context_->Release(); }

    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void** object) override {
        if (object == nullptr) {
            return E_INVALIDARG;
        }
        *object = nullptr;
        if (IsEqualIID(riid, IID_IUnknown) || IsEqualIID(riid, IID_ITfEditSession)) {
            *object = static_cast<ITfEditSession*>(this);
            AddRef();
            return S_OK;
        }
        return E_NOINTERFACE;
    }

    ULONG STDMETHODCALLTYPE AddRef() override { return ++references_; }

    ULONG STDMETHODCALLTYPE Release() override {
        const auto remaining = --references_;
        if (remaining == 0) {
            delete this;
        }
        return remaining;
    }

protected:
    ITfContext* context_;

private:
    std::atomic<ULONG> references_{1};
};

class TsfReplacementRange final : public IReplacementRange {
public:
    TsfReplacementRange(ITfContext* context, ITfRange* range, TfEditCookie edit_cookie)
        : context_(context), range_(range), edit_cookie_(edit_cookie) {}

    [[nodiscard]] std::wstring text() const override {
        std::array<wchar_t, 256> buffer{};
        ULONG fetched = 0;
        if (FAILED(range_->GetText(edit_cookie_, 0, buffer.data(),
                                   static_cast<ULONG>(buffer.size()), &fetched))) {
            return {};
        }
        return {buffer.data(), fetched};
    }

    [[nodiscard]] bool is_caret_adjacent() const override {
        TF_SELECTION selection{};
        ULONG fetched = 0;
        if (FAILED(context_->GetSelection(edit_cookie_, TF_DEFAULT_SELECTION, 1, &selection, &fetched)) ||
            fetched != 1 || selection.range == nullptr) {
            return false;
        }

        BOOL is_empty = FALSE;
        LONG comparison = 1;
        const auto empty_result = selection.range->IsEmpty(edit_cookie_, &is_empty);
        const auto compare_result = range_->CompareEnd(
            edit_cookie_, selection.range, TF_ANCHOR_START, &comparison);
        selection.range->Release();
        return SUCCEEDED(empty_result) && SUCCEEDED(compare_result) && is_empty && comparison == 0;
    }

    bool replace_with(std::wstring_view replacement) override {
        return SUCCEEDED(range_->SetText(edit_cookie_, 0, replacement.data(),
                                         static_cast<LONG>(replacement.size())));
    }

private:
    ITfContext* context_;
    ITfRange* range_;
    TfEditCookie edit_cookie_;
};

class CommitLetterEditSession final : public EditSessionBase {
public:
    CommitLetterEditSession(ITfContext* context, wchar_t letter, ITfRange* existing_range)
        : EditSessionBase(context), letter_(letter), existing_range_(existing_range) {
        if (existing_range_ != nullptr) {
            existing_range_->AddRef();
        }
    }

    ~CommitLetterEditSession() override {
        if (existing_range_ != nullptr) {
            existing_range_->Release();
        }
        if (captured_range_ != nullptr) {
            captured_range_->Release();
        }
    }

    HRESULT STDMETHODCALLTYPE DoEditSession(TfEditCookie edit_cookie) override {
        ITfInsertAtSelection* inserter = nullptr;
        const auto query_result = context_->QueryInterface(IID_ITfInsertAtSelection,
                                                            reinterpret_cast<void**>(&inserter));
        if (FAILED(query_result)) {
            result_ = query_result;
            return query_result;
        }

        ITfRange* inserted_range = nullptr;
        result_ = inserter->InsertTextAtSelection(edit_cookie, 0, &letter_, 1, &inserted_range);
        inserter->Release();
        if (FAILED(result_) || inserted_range == nullptr) {
            return result_;
        }

        if (existing_range_ != nullptr) {
            result_ = existing_range_->ShiftEndToRange(edit_cookie, inserted_range, TF_ANCHOR_END);
            inserted_range->Release();
            if (FAILED(result_)) {
                return result_;
            }
            captured_range_ = existing_range_;
            captured_range_->AddRef();
        } else {
            captured_range_ = inserted_range;
        }
        return result_;
    }

    [[nodiscard]] bool succeeded() const { return SUCCEEDED(result_) && captured_range_ != nullptr; }

    ITfRange* take_captured_range() {
        ITfRange* result = captured_range_;
        captured_range_ = nullptr;
        return result;
    }

private:
    wchar_t letter_;
    ITfRange* existing_range_{};
    ITfRange* captured_range_{};
    HRESULT result_{E_FAIL};
};

class ReplacePinyinEditSession final : public EditSessionBase {
public:
    ReplacePinyinEditSession(ITfContext* context,
                             ITfRange* range,
                             std::wstring expected,
                             std::wstring candidate)
        : EditSessionBase(context), range_(range), expected_(std::move(expected)), candidate_(std::move(candidate)) {
        range_->AddRef();
    }

    ~ReplacePinyinEditSession() override { range_->Release(); }

    HRESULT STDMETHODCALLTYPE DoEditSession(TfEditCookie edit_cookie) override {
        TsfReplacementRange guarded_range(context_, range_, edit_cookie);
        replaced_ = ReplaceIfUnchanged(guarded_range, expected_, candidate_);
        result_ = replaced_ ? S_OK : S_FALSE;
        return result_;
    }

    [[nodiscard]] bool replaced() const { return replaced_; }

private:
    ITfRange* range_;
    std::wstring expected_;
    std::wstring candidate_;
    bool replaced_{false};
    HRESULT result_{E_FAIL};
};

class TextExtentEditSession final : public EditSessionBase {
public:
    TextExtentEditSession(ITfContext* context, ITfRange* range)
        : EditSessionBase(context), range_(range) {
        range_->AddRef();
    }

    ~TextExtentEditSession() override { range_->Release(); }

    HRESULT STDMETHODCALLTYPE DoEditSession(TfEditCookie edit_cookie) override {
        ITfContextView* view = nullptr;
        result_ = context_->GetActiveView(&view);
        if (FAILED(result_) || view == nullptr) {
            if (view != nullptr) {
                view->Release();
            }
            return result_;
        }

        BOOL clipped = FALSE;
        RECT rectangle{};
        result_ = view->GetTextExt(edit_cookie, range_, &rectangle, &clipped);
        if (SUCCEEDED(result_)) {
            HWND owner = nullptr;
            if (FAILED(view->GetWnd(&owner)) || owner == nullptr) {
                owner = GetFocus();
            }
            if (owner == nullptr) {
                owner = GetForegroundWindow();
            }
            extent_ = TextRangeExtent{rectangle, owner, true};
        }
        view->Release();
        return result_;
    }

    [[nodiscard]] bool succeeded() const { return SUCCEEDED(result_) && extent_.valid; }
    [[nodiscard]] const TextRangeExtent& extent() const { return extent_; }

private:
    ITfRange* range_;
    TextRangeExtent extent_{};
    HRESULT result_{E_FAIL};
};

template <typename Session>
bool RunWriteSession(ITfContext* context, TfClientId client_id, Session* session) {
    HRESULT session_result = E_FAIL;
    const auto request_result = context->RequestEditSession(
        client_id, session, TF_ES_SYNC | TF_ES_READWRITE, &session_result);
    return SUCCEEDED(request_result) && SUCCEEDED(session_result);
}

}  // namespace

bool CommitAsciiLetter(ITfContext* context,
                       TfClientId client_id,
                       wchar_t letter,
                       ITfRange* existing_range,
                       ITfRange** captured_range) {
    if (context == nullptr || captured_range == nullptr) {
        return false;
    }
    *captured_range = nullptr;

    auto* session = new CommitLetterEditSession(context, letter, existing_range);
    const bool completed = RunWriteSession(context, client_id, session);
    if (!completed || !session->succeeded()) {
        session->Release();
        return false;
    }
    *captured_range = session->take_captured_range();
    session->Release();
    return *captured_range != nullptr;
}

bool ReplaceCapturedPinyin(ITfContext* context,
                            TfClientId client_id,
                            ITfRange* captured_range,
                            std::wstring_view expected_pinyin,
                            std::wstring_view candidate) {
    if (context == nullptr || captured_range == nullptr || expected_pinyin.empty() || candidate.empty()) {
        return false;
    }

    auto* session = new ReplacePinyinEditSession(
        context, captured_range, std::wstring(expected_pinyin), std::wstring(candidate));
    const bool completed = RunWriteSession(context, client_id, session);
    const bool replaced = completed && session->replaced();
    session->Release();
    return replaced;
}

bool GetTextRangeExtent(ITfContext* context,
                        TfClientId client_id,
                        ITfRange* captured_range,
                        TextRangeExtent* extent) {
    if (context == nullptr || captured_range == nullptr || extent == nullptr) {
        return false;
    }
    *extent = {};

    auto* session = new TextExtentEditSession(context, captured_range);
    HRESULT session_result = E_FAIL;
    const auto request_result = context->RequestEditSession(
        client_id, session, TF_ES_SYNC | TF_ES_READ, &session_result);
    const bool completed = SUCCEEDED(request_result) && SUCCEEDED(session_result) &&
                           session->succeeded();
    if (completed) {
        *extent = session->extent();
    }
    session->Release();
    return completed;
}

#endif

}  // namespace code_first_pinyin

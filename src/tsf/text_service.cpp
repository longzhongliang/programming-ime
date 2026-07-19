#include "tsf/text_service.h"

#include "core/intent_classifier.h"
#include "tsf/edit_session.h"

#include <algorithm>
#include <array>
#include <filesystem>
#include <string>
#include <utility>

namespace code_first_pinyin {

namespace {

bool IsAsciiLetter(WPARAM key) {
    return key >= L'A' && key <= L'Z';
}

bool IsCandidateDigit(WPARAM key) {
    return key >= L'1' && key <= L'9';
}

CandidatePageKey ToCandidatePageKey(WPARAM key) {
    if (key == VK_OEM_MINUS || key == VK_SUBTRACT) {
        return CandidatePageKey::Previous;
    }
    if (key == VK_OEM_PLUS || key == VK_ADD) {
        return CandidatePageKey::Next;
    }
    if (IsCandidateDigit(key)) {
        return static_cast<CandidatePageKey>(
            static_cast<int>(CandidatePageKey::Digit1) + static_cast<int>(key - L'1'));
    }
    return CandidatePageKey::Other;
}

bool HasCommandModifier() {
    return (GetKeyState(VK_CONTROL) & 0x8000) != 0 || (GetKeyState(VK_MENU) & 0x8000) != 0;
}

bool IsShiftPressed() {
    return (GetKeyState(VK_SHIFT) & 0x8000) != 0;
}

bool IsCapsLockOn() {
    return (GetKeyState(VK_CAPITAL) & 0x0001) != 0;
}

std::wstring Utf8ToWide(const std::string& value) {
    if (value.empty()) {
        return {};
    }
    const auto length = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, value.data(),
                                            static_cast<int>(value.size()), nullptr, 0);
    if (length <= 0) {
        return {};
    }
    std::wstring result(static_cast<std::size_t>(length), L'\0');
    if (MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, value.data(),
                            static_cast<int>(value.size()), result.data(), length) != length) {
        return {};
    }
    return result;
}

std::filesystem::path BundledDictionaryPath() {
    HMODULE module = nullptr;
    if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
                                GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                            reinterpret_cast<LPCWSTR>(&BundledDictionaryPath), &module) ||
        module == nullptr) {
        return L"pinyin_open_source.tsv";
    }

    std::array<wchar_t, 32768> module_path{};
    const auto length = GetModuleFileNameW(module, module_path.data(),
                                           static_cast<DWORD>(module_path.size()));
    if (length == 0 || length == module_path.size()) {
        return L"pinyin_open_source.tsv";
    }
    return std::filesystem::path(std::wstring_view(module_path.data(), length)).parent_path() /
           L"pinyin_open_source.tsv";
}

}  // namespace

TextService::TextService() = default;

TextService::~TextService() {
    (void)Deactivate();
}

HRESULT STDMETHODCALLTYPE TextService::QueryInterface(REFIID riid, void** object) {
    if (object == nullptr) {
        return E_INVALIDARG;
    }
    *object = nullptr;
    if (IsEqualIID(riid, IID_IUnknown) || IsEqualIID(riid, IID_ITfTextInputProcessor) ||
        IsEqualIID(riid, IID_ITfTextInputProcessorEx)) {
        *object = static_cast<ITfTextInputProcessorEx*>(this);
    } else if (IsEqualIID(riid, IID_ITfKeyEventSink)) {
        *object = static_cast<ITfKeyEventSink*>(this);
    } else {
        return E_NOINTERFACE;
    }
    AddRef();
    return S_OK;
}

ULONG STDMETHODCALLTYPE TextService::AddRef() {
    return ++references_;
}

ULONG STDMETHODCALLTYPE TextService::Release() {
    const auto remaining = --references_;
    if (remaining == 0) {
        delete this;
    }
    return remaining;
}

HRESULT STDMETHODCALLTYPE TextService::Activate(ITfThreadMgr* thread_manager, TfClientId client_id) {
    return ActivateEx(thread_manager, client_id, 0);
}

HRESULT STDMETHODCALLTYPE TextService::ActivateEx(ITfThreadMgr* thread_manager,
                                                   TfClientId client_id,
                                                   DWORD /* flags */) {
    if (thread_manager == nullptr) {
        return E_INVALIDARG;
    }
    (void)Deactivate();

    ITfKeystrokeMgr* keystroke_manager = nullptr;
    const auto query_result = thread_manager->QueryInterface(
        IID_ITfKeystrokeMgr, reinterpret_cast<void**>(&keystroke_manager));
    if (FAILED(query_result)) {
        return query_result;
    }
    const auto advise_result = keystroke_manager->AdviseKeyEventSink(client_id, this, TRUE);
    if (FAILED(advise_result)) {
        keystroke_manager->Release();
        return advise_result;
    }

    thread_manager_ = thread_manager;
    thread_manager_->AddRef();
    keystroke_manager_ = keystroke_manager;
    client_id_ = client_id;
    settings_ = settings_store_.Load();
    candidate_ui_ = new CandidateUi(thread_manager_);
    return S_OK;
}

HRESULT STDMETHODCALLTYPE TextService::Deactivate() {
    clear_candidate_state();
    if (candidate_ui_ != nullptr) {
        candidate_ui_->Release();
        candidate_ui_ = nullptr;
    }
    (void)input_state_.Handle('\x1b');
    if (keystroke_manager_ != nullptr) {
        (void)keystroke_manager_->UnadviseKeyEventSink(client_id_);
        keystroke_manager_->Release();
        keystroke_manager_ = nullptr;
    }
    if (thread_manager_ != nullptr) {
        thread_manager_->Release();
        thread_manager_ = nullptr;
    }
    client_id_ = TF_CLIENTID_NULL;
    return S_OK;
}

HRESULT STDMETHODCALLTYPE TextService::OnSetFocus(BOOL /* foreground */) {
    return S_OK;
}

HRESULT STDMETHODCALLTYPE TextService::OnTestKeyDown(ITfContext* context,
                                                      WPARAM key,
                                                      LPARAM /* lparam */,
                                                      BOOL* eaten) {
    if (eaten == nullptr) {
        return E_INVALIDARG;
    }
    *eaten = can_handle_key(key) && context != nullptr ? TRUE : FALSE;
    return S_OK;
}

HRESULT STDMETHODCALLTYPE TextService::OnTestKeyUp(ITfContext* /* context */,
                                                    WPARAM /* key */,
                                                    LPARAM /* lparam */,
                                                    BOOL* eaten) {
    if (eaten == nullptr) {
        return E_INVALIDARG;
    }
    *eaten = FALSE;
    return S_OK;
}

HRESULT STDMETHODCALLTYPE TextService::OnKeyDown(ITfContext* context,
                                                  WPARAM key,
                                                  LPARAM /* lparam */,
                                                  BOOL* eaten) {
    if (eaten == nullptr) {
        return E_INVALIDARG;
    }
    *eaten = FALSE;
    if (context == nullptr || HasCommandModifier()) {
        return S_OK;
    }

    if (key == VK_OEM_3) {
        settings_.input_mode = settings_.input_mode == InputMode::Automatic ? InputMode::Manual
                                                                              : InputMode::Automatic;
        (void)settings_store_.Save(settings_);
        update_candidates(context);
        *eaten = TRUE;
        return S_OK;
    }

    if (IsAsciiLetter(key)) {
        const auto letter = ResolveAsciiLetter(
            static_cast<char>(key), IsShiftPressed(), IsCapsLockOn());
        if (!commit_letter(context, static_cast<wchar_t>(letter))) {
            return S_OK;
        }
        const auto result = input_state_.Handle(letter);
        if (result.action == InputAction::RefreshCandidates) {
            update_candidates(context);
        } else {
            // Uppercase starts a code sequence. Release the captured range so
            // neither it nor its lowercase suffix can be selected by a digit.
            clear_candidate_state();
        }
        *eaten = TRUE;
        return S_OK;
    }

    if (key == VK_ESCAPE && input_state_.has_pending_candidates()) {
        (void)input_state_.Handle('\x1b');
        clear_candidate_state();
        *eaten = TRUE;
        return S_OK;
    }

    const auto page_decision = DecideCandidatePageKey(
        candidate_page_state_, ToCandidatePageKey(key), candidate_navigation_active_);
    if (page_decision.action == CandidatePageAction::Previous ||
        page_decision.action == CandidatePageAction::Next ||
        page_decision.action == CandidatePageAction::Stay) {
        change_candidate_page(context, page_decision.action);
        *eaten = TRUE;
        return S_OK;
    }

    if (page_decision.action == CandidatePageAction::Select) {
        const auto index = page_decision.candidate_index;
        if (index >= candidates_.size()) {
            return S_OK;
        }
        const auto expected_pinyin = input_state_.pending_letters();
        const auto replaced = select_candidate(context, index, expected_pinyin);
        (void)input_state_.Handle(static_cast<char>(key));
        if (replaced) {
            clear_candidate_state();
            *eaten = TRUE;
        } else {
            // A stale range is never deleted.  The number remains an IDE key.
            clear_candidate_state();
        }
        return S_OK;
    }

    // Tab, code punctuation, and all other keys retain their editor behavior.
    (void)input_state_.Handle(static_cast<char>(key));
    clear_candidate_state();
    return S_OK;
}

HRESULT STDMETHODCALLTYPE TextService::OnKeyUp(ITfContext* /* context */,
                                                WPARAM /* key */,
                                                LPARAM /* lparam */,
                                                BOOL* eaten) {
    if (eaten == nullptr) {
        return E_INVALIDARG;
    }
    *eaten = FALSE;
    return S_OK;
}

HRESULT STDMETHODCALLTYPE TextService::OnPreservedKey(ITfContext* /* context */,
                                                       REFGUID /* guid */,
                                                       BOOL* eaten) {
    if (eaten == nullptr) {
        return E_INVALIDARG;
    }
    *eaten = FALSE;
    return S_OK;
}

bool TextService::can_handle_key(WPARAM key) const {
    if (HasCommandModifier()) {
        return false;
    }
    if (IsAsciiLetter(key)) {
        return true;
    }
    if (key == VK_OEM_3) {
        return true;
    }
    if (key == VK_ESCAPE) {
        return input_state_.has_pending_candidates();
    }
    const auto page_decision = DecideCandidatePageKey(
        candidate_page_state_, ToCandidatePageKey(key), candidate_navigation_active_);
    if (page_decision.action == CandidatePageAction::Previous ||
        page_decision.action == CandidatePageAction::Next ||
        page_decision.action == CandidatePageAction::Stay) {
        return true;
    }
    if (page_decision.action == CandidatePageAction::Select) {
        return replacement_range_ != nullptr && page_decision.candidate_index < candidates_.size();
    }
    return false;
}

bool TextService::commit_letter(ITfContext* context, wchar_t letter) {
    ITfRange* captured_range = nullptr;
    if (!CommitAsciiLetter(context, client_id_, letter, replacement_range_, &captured_range)) {
        return false;
    }
    set_replacement_range(captured_range);
    return true;
}

bool TextService::select_candidate(ITfContext* context,
                                   std::size_t index,
                                   std::string_view expected_pinyin) {
    if (replacement_range_ == nullptr || index >= candidates_.size()) {
        return false;
    }
    const auto candidate = Utf8ToWide(candidates_[index].text);
    return ReplaceCapturedPinyin(context, client_id_, replacement_range_,
                                 std::wstring(expected_pinyin.begin(), expected_pinyin.end()),
                                 candidate);
}

void TextService::update_candidates(ITfContext* context) {
    candidates_.clear();
    candidate_cursor_.reset();
    candidate_page_state_ = {};
    candidate_navigation_active_ = false;
    bool should_show = false;
    try {
        if (!dictionary_loaded_) {
            pinyin_engine_ = PinyinEngine::LoadFromTsv(BundledDictionaryPath());
            dictionary_loaded_ = true;
        }
        const auto& pending = input_state_.pending_letters();
        const bool has_prefix = pinyin_engine_.HasReadingPrefix(pending);
        auto cursor = pinyin_engine_.StartLookup(pending);
        auto first_page = cursor.NextPage(9);
        should_show = IntentClassifier::ShouldOfferCandidates(
            pending, has_prefix || !first_page.candidates.empty(), settings_.input_mode);
        if (should_show) {
            candidate_cursor_ = std::make_unique<PinyinCandidateCursor>(std::move(cursor));
            candidates_ = std::move(first_page.candidates);
            candidate_page_state_ = {0, first_page.has_more};
            candidate_navigation_active_ = true;
        }
    } catch (...) {
        // The local-only dictionary is optional while this development DLL is
        // under development; a missing file must never block normal typing.
        dictionary_loaded_ = false;
    }
    show_current_candidates(context, should_show);
}

void TextService::change_candidate_page(ITfContext* context, CandidatePageAction action) {
    if (action == CandidatePageAction::Previous && candidate_page_state_.has_previous()) {
        const auto page = candidate_cursor_ == nullptr ? CandidatePage{} : candidate_cursor_->PreviousPage();
        if (page.candidates.empty()) {
            return;
        }
        --candidate_page_state_.current_page;
        candidates_ = page.candidates;
        candidate_page_state_.has_next = page.has_more;
    } else if (action == CandidatePageAction::Next && candidate_page_state_.has_next) {
        const auto page = candidate_cursor_ == nullptr ? CandidatePage{} : candidate_cursor_->NextPage(9);
        if (page.candidates.empty()) {
            return;
        }
        ++candidate_page_state_.current_page;
        candidates_ = page.candidates;
        candidate_page_state_.has_next = page.has_more;
    } else {
        return;
    }
    show_current_candidates(context, true);
}

void TextService::show_current_candidates(ITfContext* context, bool show_preedit) {
    if (candidate_ui_ == nullptr) {
        return;
    }
    CandidateWindowAnchor anchor{};
    TextRangeExtent extent{};
    if (GetTextRangeExtent(context, client_id_, replacement_range_, &extent)) {
        anchor = CandidateWindowAnchor{extent.rectangle, extent.owner, extent.valid};
    }
    candidate_ui_->Update(input_state_.pending_letters(), show_preedit, candidates_,
                          candidate_page_state_.current_page,
                          candidate_page_state_.has_previous(),
                          candidate_page_state_.has_next, anchor);
}

void TextService::clear_candidate_state() {
    candidates_.clear();
    candidate_cursor_.reset();
    candidate_page_state_ = {};
    candidate_navigation_active_ = false;
    if (candidate_ui_ != nullptr) {
        candidate_ui_->Cancel();
    }
    set_replacement_range(nullptr);
}

void TextService::set_replacement_range(ITfRange* range) {
    if (replacement_range_ != nullptr) {
        replacement_range_->Release();
    }
    replacement_range_ = range;
}

}  // namespace code_first_pinyin

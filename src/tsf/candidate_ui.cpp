#include "tsf/candidate_ui.h"

#include "tsf/guids.h"

#include <algorithm>
#include <oleauto.h>
#include <string>

namespace code_first_pinyin {

namespace {

constexpr std::size_t kMaximumCandidates = 9;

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

}  // namespace

void CandidateUiModel::Update(bool high_confidence, const std::vector<std::wstring>& candidates) {
    candidates_.clear();
    if (!high_confidence) {
        visible_ = false;
        return;
    }

    const auto count = (std::min)(candidates.size(), kMaximumCandidates);
    candidates_.insert(candidates_.end(), candidates.begin(), candidates.begin() + count);
    visible_ = !candidates_.empty();
}

void CandidateUiModel::Cancel() {
    candidates_.clear();
    visible_ = false;
}

bool CandidateUiModel::is_visible() const noexcept {
    return visible_;
}

std::size_t CandidateUiModel::count() const noexcept {
    return candidates_.size();
}

std::wstring CandidateUiModel::display_text(std::size_t index) const {
    if (index >= candidates_.size()) {
        return {};
    }
    return std::to_wstring(index + 1) + L". " + candidates_[index];
}

CandidateUi::CandidateUi(ITfThreadMgr* thread_manager) {
    if (thread_manager != nullptr) {
        (void)thread_manager->QueryInterface(
            IID_ITfUIElementMgr, reinterpret_cast<void**>(&ui_element_manager_));
    }
}

CandidateUi::~CandidateUi() {
    EndUiElement();
    if (ui_element_manager_ != nullptr) {
        ui_element_manager_->Release();
    }
}

HRESULT STDMETHODCALLTYPE CandidateUi::QueryInterface(REFIID riid, void** object) {
    if (object == nullptr) {
        return E_INVALIDARG;
    }
    *object = nullptr;
    if (IsEqualIID(riid, IID_IUnknown) || IsEqualIID(riid, IID_ITfUIElement) ||
        IsEqualIID(riid, IID_ITfCandidateListUIElement)) {
        *object = static_cast<ITfCandidateListUIElement*>(this);
        AddRef();
        return S_OK;
    }
    return E_NOINTERFACE;
}

ULONG STDMETHODCALLTYPE CandidateUi::AddRef() {
    return ++references_;
}

ULONG STDMETHODCALLTYPE CandidateUi::Release() {
    const auto remaining = --references_;
    if (remaining == 0) {
        delete this;
    }
    return remaining;
}

HRESULT STDMETHODCALLTYPE CandidateUi::GetDescription(BSTR* description) {
    if (description == nullptr) {
        return E_INVALIDARG;
    }
    *description = SysAllocString(L"Code-First Pinyin candidates");
    return *description == nullptr ? E_OUTOFMEMORY : S_OK;
}

HRESULT STDMETHODCALLTYPE CandidateUi::GetGUID(GUID* guid) {
    if (guid == nullptr) {
        return E_INVALIDARG;
    }
    *guid = kCandidateUiGuid;
    return S_OK;
}

HRESULT STDMETHODCALLTYPE CandidateUi::Show(BOOL show) {
    shown_ = show != FALSE;
    return S_OK;
}

HRESULT STDMETHODCALLTYPE CandidateUi::IsShown(BOOL* show) {
    if (show == nullptr) {
        return E_INVALIDARG;
    }
    *show = shown_ ? TRUE : FALSE;
    return S_OK;
}

HRESULT STDMETHODCALLTYPE CandidateUi::GetUpdatedFlags(DWORD* flags) {
    if (flags == nullptr) {
        return E_INVALIDARG;
    }
    *flags = TF_CLUIE_STRING | TF_CLUIE_COUNT | TF_CLUIE_SELECTION | TF_CLUIE_PAGEINDEX |
             TF_CLUIE_CURRENTPAGE;
    return S_OK;
}

HRESULT STDMETHODCALLTYPE CandidateUi::GetDocumentMgr(ITfDocumentMgr** document_manager) {
    if (document_manager == nullptr) {
        return E_INVALIDARG;
    }
    *document_manager = nullptr;
    return E_NOTIMPL;
}

HRESULT STDMETHODCALLTYPE CandidateUi::GetCount(UINT* count) {
    if (count == nullptr) {
        return E_INVALIDARG;
    }
    *count = static_cast<UINT>(model_.count());
    return S_OK;
}

HRESULT STDMETHODCALLTYPE CandidateUi::GetSelection(UINT* selection) {
    if (selection == nullptr) {
        return E_INVALIDARG;
    }
    *selection = 0;
    return S_OK;
}

HRESULT STDMETHODCALLTYPE CandidateUi::GetString(UINT index, BSTR* text) {
    if (text == nullptr) {
        return E_INVALIDARG;
    }
    *text = nullptr;
    const auto display_text = model_.display_text(index);
    if (display_text.empty()) {
        return E_INVALIDARG;
    }
    *text = SysAllocStringLen(display_text.data(), static_cast<UINT>(display_text.size()));
    return *text == nullptr ? E_OUTOFMEMORY : S_OK;
}

HRESULT STDMETHODCALLTYPE CandidateUi::GetPageIndex(UINT* indexes, UINT size, UINT* page_count) {
    if (page_count == nullptr || (size > 0 && indexes == nullptr)) {
        return E_INVALIDARG;
    }
    if (size > 0) {
        indexes[0] = 0;
    }
    *page_count = model_.count() == 0 ? 0 : 1;
    return S_OK;
}

HRESULT STDMETHODCALLTYPE CandidateUi::SetPageIndex(UINT* indexes, UINT page_count) {
    if (page_count > 0 && indexes == nullptr) {
        return E_INVALIDARG;
    }
    return page_count <= 1 ? S_OK : E_INVALIDARG;
}

HRESULT STDMETHODCALLTYPE CandidateUi::GetCurrentPage(UINT* page) {
    if (page == nullptr) {
        return E_INVALIDARG;
    }
    *page = 0;
    return S_OK;
}

void CandidateUi::Update(bool high_confidence, const std::vector<Candidate>& candidates) {
    std::vector<std::wstring> display_candidates;
    display_candidates.reserve(candidates.size());
    for (const auto& candidate : candidates) {
        const auto text = Utf8ToWide(candidate.text);
        if (!text.empty()) {
            display_candidates.push_back(text);
        }
    }
    model_.Update(high_confidence, display_candidates);
    if (!model_.is_visible()) {
        EndUiElement();
        return;
    }

    if (!began_) {
        if (ui_element_manager_ == nullptr) {
            return;
        }
        BOOL show = TRUE;
        if (SUCCEEDED(ui_element_manager_->BeginUIElement(this, &show, &ui_element_id_))) {
            began_ = true;
            shown_ = show != FALSE;
        }
        return;
    }
    NotifyUpdated();
}

void CandidateUi::Cancel() {
    model_.Cancel();
    EndUiElement();
}

void CandidateUi::NotifyUpdated() {
    if (began_ && ui_element_manager_ != nullptr) {
        (void)ui_element_manager_->UpdateUIElement(ui_element_id_);
    }
}

void CandidateUi::EndUiElement() {
    if (began_ && ui_element_manager_ != nullptr) {
        (void)ui_element_manager_->EndUIElement(ui_element_id_);
    }
    began_ = false;
    shown_ = false;
    ui_element_id_ = TF_INVALID_UIELEMENTID;
}

}  // namespace code_first_pinyin

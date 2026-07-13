#pragma once

#include "core/pinyin_engine.h"

#include <atomic>
#include <msctf.h>
#include <string>
#include <vector>

namespace code_first_pinyin {

class CandidateUiModel {
public:
    void Update(bool high_confidence, const std::vector<std::wstring>& candidates);
    void Cancel();

    [[nodiscard]] bool is_visible() const noexcept;
    [[nodiscard]] std::size_t count() const noexcept;
    [[nodiscard]] std::wstring display_text(std::size_t index) const;

private:
    std::vector<std::wstring> candidates_;
    bool visible_{false};
};

// An in-proc TSF UI element backed by CandidateUiModel. The model enforces the
// high-confidence and top-nine policy independently of Windows UI services.
class CandidateUi final : public ITfCandidateListUIElement {
public:
    explicit CandidateUi(ITfThreadMgr* thread_manager);
    ~CandidateUi();

    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void** object) override;
    ULONG STDMETHODCALLTYPE AddRef() override;
    ULONG STDMETHODCALLTYPE Release() override;

    HRESULT STDMETHODCALLTYPE GetDescription(BSTR* description) override;
    HRESULT STDMETHODCALLTYPE GetGUID(GUID* guid) override;
    HRESULT STDMETHODCALLTYPE Show(BOOL show) override;
    HRESULT STDMETHODCALLTYPE IsShown(BOOL* show) override;
    HRESULT STDMETHODCALLTYPE GetUpdatedFlags(DWORD* flags) override;
    HRESULT STDMETHODCALLTYPE GetDocumentMgr(ITfDocumentMgr** document_manager) override;
    HRESULT STDMETHODCALLTYPE GetCount(UINT* count) override;
    HRESULT STDMETHODCALLTYPE GetSelection(UINT* selection) override;
    HRESULT STDMETHODCALLTYPE GetString(UINT index, BSTR* text) override;
    HRESULT STDMETHODCALLTYPE GetPageIndex(UINT* indexes, UINT size, UINT* page_count) override;
    HRESULT STDMETHODCALLTYPE SetPageIndex(UINT* indexes, UINT page_count) override;
    HRESULT STDMETHODCALLTYPE GetCurrentPage(UINT* page) override;

    void Update(bool high_confidence, const std::vector<Candidate>& candidates);
    void Cancel();

private:
    void NotifyUpdated();
    void EndUiElement();

    std::atomic<ULONG> references_{1};
    ITfUIElementMgr* ui_element_manager_{};
    CandidateUiModel model_;
    DWORD ui_element_id_{TF_INVALID_UIELEMENTID};
    bool began_{false};
    bool shown_{false};
};

}  // namespace code_first_pinyin

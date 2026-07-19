#pragma once

#include "core/pinyin_engine.h"
#include "tsf/candidate_window.h"

#include <atomic>
#include <msctf.h>
#include <string>
#include <vector>

namespace code_first_pinyin {

using CandidateUiModel = CandidateWindowModel;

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

    void Update(std::string_view preedit,
                bool show_preedit,
                const std::vector<Candidate>& candidates,
                std::size_t current_page = 0,
                bool has_previous = false,
                bool has_next = false,
                CandidateWindowAnchor anchor = {});
    void Cancel();

private:
    void NotifyUpdated();
    void EndUiElement();

    std::atomic<ULONG> references_{1};
    ITfUIElementMgr* ui_element_manager_{};
    CandidateUiModel model_;
    CandidateWindow candidate_window_;
    DWORD ui_element_id_{TF_INVALID_UIELEMENTID};
    bool began_{false};
    bool shown_{false};
};

}  // namespace code_first_pinyin

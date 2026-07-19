#pragma once

#include "core/candidate_paging.h"
#include "core/input_state.h"
#include "core/pinyin_engine.h"
#include "tsf/candidate_ui.h"
#include "tsf/settings.h"

#include <atomic>
#include <memory>
#include <msctf.h>
#include <string>
#include <vector>

namespace code_first_pinyin {

class TextService final : public ITfTextInputProcessorEx, public ITfKeyEventSink {
public:
    TextService();
    ~TextService();

    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void** object) override;
    ULONG STDMETHODCALLTYPE AddRef() override;
    ULONG STDMETHODCALLTYPE Release() override;

    HRESULT STDMETHODCALLTYPE Activate(ITfThreadMgr* thread_manager, TfClientId client_id) override;
    HRESULT STDMETHODCALLTYPE ActivateEx(ITfThreadMgr* thread_manager,
                                         TfClientId client_id,
                                         DWORD flags) override;
    HRESULT STDMETHODCALLTYPE Deactivate() override;

    HRESULT STDMETHODCALLTYPE OnSetFocus(BOOL foreground) override;
    HRESULT STDMETHODCALLTYPE OnTestKeyDown(ITfContext* context,
                                            WPARAM key,
                                            LPARAM lparam,
                                            BOOL* eaten) override;
    HRESULT STDMETHODCALLTYPE OnTestKeyUp(ITfContext* context,
                                          WPARAM key,
                                          LPARAM lparam,
                                          BOOL* eaten) override;
    HRESULT STDMETHODCALLTYPE OnKeyDown(ITfContext* context,
                                        WPARAM key,
                                        LPARAM lparam,
                                        BOOL* eaten) override;
    HRESULT STDMETHODCALLTYPE OnKeyUp(ITfContext* context,
                                      WPARAM key,
                                      LPARAM lparam,
                                      BOOL* eaten) override;
    HRESULT STDMETHODCALLTYPE OnPreservedKey(ITfContext* context,
                                             REFGUID guid,
                                             BOOL* eaten) override;

private:
    [[nodiscard]] bool can_handle_key(WPARAM key) const;
    [[nodiscard]] bool commit_letter(ITfContext* context, wchar_t letter);
    [[nodiscard]] bool select_candidate(ITfContext* context,
                                        std::size_t index,
                                        std::string_view expected_pinyin);
    void change_candidate_page(ITfContext* context, CandidatePageAction action);
    void show_current_candidates(ITfContext* context, bool show_preedit);
    void update_candidates(ITfContext* context);
    void clear_candidate_state();
    void set_replacement_range(ITfRange* range);

    std::atomic<ULONG> references_{1};
    ITfThreadMgr* thread_manager_{};
    ITfKeystrokeMgr* keystroke_manager_{};
    TfClientId client_id_{TF_CLIENTID_NULL};
    ITfRange* replacement_range_{};
    CandidateUi* candidate_ui_{};
    InputState input_state_;
    PinyinEngine pinyin_engine_;
    SettingsStore settings_store_;
    Settings settings_;
    bool dictionary_loaded_{false};
    std::vector<Candidate> candidates_;
    std::unique_ptr<PinyinCandidateCursor> candidate_cursor_;
    CandidatePageState candidate_page_state_;
    bool candidate_navigation_active_{false};
};

}  // namespace code_first_pinyin

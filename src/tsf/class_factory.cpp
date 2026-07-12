#include "tsf/guids.h"
#include "tsf/text_service.h"

#include <atomic>

namespace code_first_pinyin {

std::atomic<ULONG> server_locks{0};

class TextServiceClassFactory final : public IClassFactory {
public:
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void** object) override {
        if (object == nullptr) {
            return E_INVALIDARG;
        }
        *object = nullptr;
        if (!IsEqualIID(riid, IID_IUnknown) && !IsEqualIID(riid, IID_IClassFactory)) {
            return E_NOINTERFACE;
        }
        *object = static_cast<IClassFactory*>(this);
        AddRef();
        return S_OK;
    }

    ULONG STDMETHODCALLTYPE AddRef() override { return ++references_; }

    ULONG STDMETHODCALLTYPE Release() override {
        const auto remaining = --references_;
        if (remaining == 0) {
            delete this;
        }
        return remaining;
    }

    HRESULT STDMETHODCALLTYPE CreateInstance(IUnknown* outer, REFIID riid, void** object) override {
        if (object == nullptr) {
            return E_INVALIDARG;
        }
        *object = nullptr;
        if (outer != nullptr) {
            return CLASS_E_NOAGGREGATION;
        }

        auto* service = new TextService();
        const auto result = service->QueryInterface(riid, object);
        service->Release();
        return result;
    }

    HRESULT STDMETHODCALLTYPE LockServer(BOOL lock) override {
        if (lock) {
            ++server_locks;
        } else if (server_locks != 0) {
            --server_locks;
        }
        return S_OK;
    }

private:
    std::atomic<ULONG> references_{1};
};

}  // namespace code_first_pinyin

STDAPI DllGetClassObject(REFCLSID class_id, REFIID riid, void** object) {
    if (object == nullptr) {
        return E_INVALIDARG;
    }
    *object = nullptr;
    if (!IsEqualCLSID(class_id, code_first_pinyin::kTextServiceClsid)) {
        return CLASS_E_CLASSNOTAVAILABLE;
    }

    auto* factory = new code_first_pinyin::TextServiceClassFactory();
    const auto result = factory->QueryInterface(riid, object);
    factory->Release();
    return result;
}

STDAPI DllCanUnloadNow() {
    // Registration and loading are not performed in this task.  Conservatively
    // keep the DLL resident until the process exits rather than racing TSF.
    return S_FALSE;
}

extern "C" BOOL WINAPI DllMain(HINSTANCE /* instance */, DWORD /* reason */, LPVOID /* reserved */) {
    return TRUE;
}

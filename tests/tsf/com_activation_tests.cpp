#include "tsf/guids.h"

#include <windows.h>
#include <msctf.h>

#include <iostream>

namespace {

using DllGetClassObjectFn = HRESULT(STDAPICALLTYPE*)(REFCLSID, REFIID, void**);

int Fail(const char* message, HRESULT result = E_FAIL) {
    std::cerr << message << " (0x" << std::hex << static_cast<unsigned long>(result) << ").\n";
    return 1;
}

}  // namespace

int main(int argc, char** argv) {
    if (argc != 2) {
        return Fail("Expected the TSF DLL path");
    }

    const auto module = LoadLibraryA(argv[1]);
    if (module == nullptr) {
        return Fail("LoadLibrary failed", HRESULT_FROM_WIN32(GetLastError()));
    }

    const auto get_class_object = reinterpret_cast<DllGetClassObjectFn>(
        GetProcAddress(module, "DllGetClassObject"));
    if (get_class_object == nullptr) {
        FreeLibrary(module);
        return Fail("DllGetClassObject export is missing", HRESULT_FROM_WIN32(GetLastError()));
    }

    IClassFactory* factory = nullptr;
    auto result = get_class_object(code_first_pinyin::kTextServiceClsid, IID_IClassFactory,
                                   reinterpret_cast<void**>(&factory));
    if (FAILED(result)) {
        FreeLibrary(module);
        return Fail("Class factory creation failed", result);
    }

    ITfTextInputProcessorEx* service = nullptr;
    result = factory->CreateInstance(nullptr, IID_ITfTextInputProcessorEx,
                                     reinterpret_cast<void**>(&service));
    factory->Release();
    if (FAILED(result)) {
        FreeLibrary(module);
        return Fail("Text service creation failed", result);
    }

    service->Release();
    FreeLibrary(module);
    return 0;
}

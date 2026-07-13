#include "tsf/guids.h"

#include <windows.h>
#include <msctf.h>

#include <filesystem>
#include <iostream>
#include <string_view>

namespace {

constexpr LANGID kProfileLanguage = MAKELANGID(LANG_CHINESE, SUBLANG_CHINESE_SIMPLIFIED);
constexpr wchar_t kClsidText[] = L"{32EE4C7D-7AA5-4C88-A550-0F416C903971}";
constexpr wchar_t kClassKey[] =
    L"Software\\Classes\\CLSID\\{32EE4C7D-7AA5-4C88-A550-0F416C903971}";
constexpr wchar_t kDescription[] = L"Code-First Pinyin IME (Development)";

void PrintFailure(std::wstring_view operation, HRESULT result) {
    std::wcerr << operation << L" failed (0x" << std::hex << static_cast<unsigned long>(result)
               << L").\n";
}

HRESULT RegisterComClass(const std::filesystem::path& dll_path) {
    HKEY key = nullptr;
    const auto create_result = RegCreateKeyExW(HKEY_LOCAL_MACHINE,
                                               (std::wstring(kClassKey) + L"\\InprocServer32").c_str(),
                                               0, nullptr, 0, KEY_SET_VALUE, nullptr, &key, nullptr);
    if (create_result != ERROR_SUCCESS) {
        return HRESULT_FROM_WIN32(create_result);
    }

    const auto path = dll_path.wstring();
    const auto set_default = RegSetValueExW(
        key, nullptr, 0, REG_SZ, reinterpret_cast<const BYTE*>(path.c_str()),
        static_cast<DWORD>((path.size() + 1) * sizeof(wchar_t)));
    const auto set_threading = RegSetValueExW(
        key, L"ThreadingModel", 0, REG_SZ, reinterpret_cast<const BYTE*>(L"Apartment"),
        static_cast<DWORD>(sizeof(L"Apartment")));
    RegCloseKey(key);
    return set_default == ERROR_SUCCESS ? HRESULT_FROM_WIN32(set_threading)
                                        : HRESULT_FROM_WIN32(set_default);
}

void RemoveComClass() {
    (void)RegDeleteTreeW(HKEY_LOCAL_MACHINE, kClassKey);
}

HRESULT OpenProfileManager(ITfInputProcessorProfileMgr** manager) {
    return CoCreateInstance(CLSID_TF_InputProcessorProfiles, nullptr, CLSCTX_INPROC_SERVER,
                            IID_ITfInputProcessorProfileMgr,
                            reinterpret_cast<void**>(manager));
}

HRESULT OpenLegacyProfiles(ITfInputProcessorProfiles** profiles) {
    return CoCreateInstance(CLSID_TF_InputProcessorProfiles, nullptr, CLSCTX_INPROC_SERVER,
                            IID_ITfInputProcessorProfiles,
                            reinterpret_cast<void**>(profiles));
}

HRESULT RegisterKeyboardCategory() {
    ITfCategoryMgr* categories = nullptr;
    const auto open_result = CoCreateInstance(CLSID_TF_CategoryMgr, nullptr, CLSCTX_INPROC_SERVER,
                                              IID_ITfCategoryMgr,
                                              reinterpret_cast<void**>(&categories));
    if (FAILED(open_result)) {
        return open_result;
    }
    const auto result = categories->RegisterCategory(
        code_first_pinyin::kTextServiceClsid, GUID_TFCAT_TIP_KEYBOARD,
        code_first_pinyin::kTextServiceClsid);
    categories->Release();
    return result;
}

void UnregisterKeyboardCategory() {
    ITfCategoryMgr* categories = nullptr;
    if (SUCCEEDED(CoCreateInstance(CLSID_TF_CategoryMgr, nullptr, CLSCTX_INPROC_SERVER,
                                   IID_ITfCategoryMgr,
                                   reinterpret_cast<void**>(&categories)))) {
        (void)categories->UnregisterCategory(code_first_pinyin::kTextServiceClsid,
                                             GUID_TFCAT_TIP_KEYBOARD,
                                             code_first_pinyin::kTextServiceClsid);
        categories->Release();
    }
}

void RemoveTsfRegistration() {
    ITfInputProcessorProfileMgr* manager = nullptr;
    if (SUCCEEDED(OpenProfileManager(&manager))) {
        (void)manager->UnregisterProfile(code_first_pinyin::kTextServiceClsid, kProfileLanguage,
                                         code_first_pinyin::kTextServiceProfileGuid, 0);
        (void)manager->ReleaseInputProcessor(code_first_pinyin::kTextServiceClsid, 0);
        manager->Release();
    }

    ITfInputProcessorProfiles* profiles = nullptr;
    if (SUCCEEDED(OpenLegacyProfiles(&profiles))) {
        (void)profiles->RemoveLanguageProfile(code_first_pinyin::kTextServiceClsid,
                                              kProfileLanguage,
                                              code_first_pinyin::kTextServiceProfileGuid);
        (void)profiles->Unregister(code_first_pinyin::kTextServiceClsid);
        profiles->Release();
    }
    UnregisterKeyboardCategory();
}

int Register(const std::filesystem::path& dll_path) {
    if (!std::filesystem::is_regular_file(dll_path)) {
        std::wcerr << L"The DLL does not exist: " << dll_path.c_str() << L"\n";
        return 2;
    }

    const auto class_result = RegisterComClass(std::filesystem::absolute(dll_path));
    if (FAILED(class_result)) {
        PrintFailure(L"Machine COM registration", class_result);
        return 1;
    }

    ITfInputProcessorProfiles* profiles = nullptr;
    const auto open_result = OpenLegacyProfiles(&profiles);
    if (FAILED(open_result)) {
        RemoveComClass();
        PrintFailure(L"Opening TSF profiles", open_result);
        return 1;
    }

    const auto full_path = std::filesystem::absolute(dll_path).wstring();
    auto register_result = profiles->Register(code_first_pinyin::kTextServiceClsid);
    if (SUCCEEDED(register_result)) {
        ITfInputProcessorProfileMgr* manager = nullptr;
        const auto manager_result = OpenProfileManager(&manager);
        if (SUCCEEDED(manager_result)) {
            register_result = manager->RegisterProfile(
                code_first_pinyin::kTextServiceClsid, kProfileLanguage,
                code_first_pinyin::kTextServiceProfileGuid, kDescription,
                static_cast<ULONG>(std::size(kDescription) - 1), full_path.c_str(),
                static_cast<ULONG>(full_path.size()), 0, nullptr, 0, TRUE, 0);
            manager->Release();
        } else {
            register_result = manager_result;
        }

        // The modern profile manager can reject registration on older TSF configurations.
        // The legacy call is the documented compatibility path for the same profile data.
        if (FAILED(register_result)) {
            register_result = profiles->AddLanguageProfile(
                code_first_pinyin::kTextServiceClsid, kProfileLanguage,
                code_first_pinyin::kTextServiceProfileGuid, kDescription,
                static_cast<ULONG>(std::size(kDescription) - 1), full_path.c_str(),
                static_cast<ULONG>(full_path.size()), 0);
        }
    }
    profiles->Release();
    if (FAILED(register_result)) {
        RemoveTsfRegistration();
        RemoveComClass();
        PrintFailure(L"TSF profile registration", register_result);
        return 1;
    }

    const auto category_result = RegisterKeyboardCategory();
    if (FAILED(category_result)) {
        RemoveTsfRegistration();
        RemoveComClass();
        PrintFailure(L"TSF keyboard category registration", category_result);
        return 1;
    }

    std::wcout << L"Registered Code-First Pinyin IME for this machine.\n";
    return 0;
}

int Unregister() {
    RemoveTsfRegistration();
    RemoveComClass();
    std::wcout << L"Unregistered Code-First Pinyin IME for this machine.\n";
    return 0;
}

}  // namespace

int wmain(int argc, wchar_t** argv) {
    if (argc < 2) {
        std::wcerr << L"Usage: code_first_pinyin_register.exe register <dll-path> | unregister\n";
        return 2;
    }

    const auto initialize_result = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    if (FAILED(initialize_result)) {
        PrintFailure(L"COM initialization", initialize_result);
        return 1;
    }

    int result = 2;
    const std::wstring_view action(argv[1]);
    if (action == L"register" && argc == 3) {
        result = Register(argv[2]);
    } else if (action == L"unregister" && argc == 2) {
        result = Unregister();
    } else {
        std::wcerr << L"Usage: code_first_pinyin_register.exe register <dll-path> | unregister\n";
    }
    CoUninitialize();
    return result;
}

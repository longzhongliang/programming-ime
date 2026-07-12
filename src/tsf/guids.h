#pragma once

#include <guiddef.h>

namespace code_first_pinyin {

// Stable identifiers for this in-proc server.  Registration is intentionally
// deferred to Task 5; merely loading this DLL does not change system state.
inline constexpr CLSID kTextServiceClsid{
    0x32ee4c7d, 0x7aa5, 0x4c88, {0xa5, 0x50, 0x0f, 0x41, 0x6c, 0x90, 0x39, 0x71}};

inline constexpr GUID kTextServiceProfileGuid{
    0x50f02159, 0x014d, 0x4ad8, {0xa3, 0xd0, 0x14, 0x4f, 0x0d, 0x77, 0x31, 0x22}};

}  // namespace code_first_pinyin

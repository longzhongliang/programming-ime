#pragma once

#include <string>
#include <string_view>

namespace code_first_pinyin {

// A narrow seam around a mutable text range.  The real TSF implementation and
// unit-test fakes both use this contract so validation is tested without an IDE.
class IReplacementRange {
public:
    virtual ~IReplacementRange() = default;

    [[nodiscard]] virtual std::wstring text() const = 0;
    [[nodiscard]] virtual bool is_caret_adjacent() const = 0;
    virtual bool replace_with(std::wstring_view replacement) = 0;
};

// Replaces only a still-current pinyin range.  Callers must treat false as a
// pass-through outcome; this function never attempts a replacement on a stale
// range or moved caret.
[[nodiscard]] bool ReplaceIfUnchanged(IReplacementRange& range,
                                      std::wstring_view expected_pinyin,
                                      std::wstring_view candidate);

}  // namespace code_first_pinyin

#ifdef _WIN32

#include <msctf.h>

namespace code_first_pinyin {

// Each function requests a synchronous TSF write session.  A false result
// means no key should be eaten and, for replacement, no deletion occurred.
[[nodiscard]] bool CommitAsciiLetter(ITfContext* context,
                                     TfClientId client_id,
                                     wchar_t letter,
                                     ITfRange* existing_range,
                                     ITfRange** captured_range);

[[nodiscard]] bool ReplaceCapturedPinyin(ITfContext* context,
                                          TfClientId client_id,
                                          ITfRange* captured_range,
                                          std::wstring_view expected_pinyin,
                                          std::wstring_view candidate);

struct TextRangeExtent {
    RECT rectangle{};
    HWND owner{};
    bool valid{false};
};

// Reads screen coordinates for an existing protected range. Failure only
// affects popup placement and never changes or deletes editor text.
[[nodiscard]] bool GetTextRangeExtent(ITfContext* context,
                                      TfClientId client_id,
                                      ITfRange* captured_range,
                                      TextRangeExtent* extent);

}  // namespace code_first_pinyin

#endif

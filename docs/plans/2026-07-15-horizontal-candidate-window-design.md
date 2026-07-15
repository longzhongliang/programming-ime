# Horizontal Candidate Window Design

## Goal

Make the candidate UI reliably visible in editors and present candidates in a compact, horizontal Microsoft Pinyin-style popup while preserving the code-first behavior: letters are committed immediately, number keys select, `Tab` passes through, `Esc` cancels, and stale TSF ranges are never replaced.

## Upstream reference and boundary

Microsoft Pinyin itself is not published as an open-source project. The implementation may reuse the TSF lifecycle and text-positioning patterns from Microsoft's MIT-licensed Windows classic SampleIME, pinned to commit `77f217b3f89d4dac7864a62cc91ff7b569f26a50`.

The reusable patterns are:

- obtain the active `ITfContextView` and call `GetTextExt` inside a TSF read edit session;
- obtain the owner window with `ITfContextView::GetWnd`, falling back to the focused window;
- notify `ITfUIElementMgr` with `BeginUIElement`, `UpdateUIElement`, and `EndUIElement`;
- reposition after a layout notification or another key update.

The old SampleIME candidate renderer is not copied. It targets an older Windows UI and has a documented no-show report on newer Windows. This project keeps only the upstream license and provenance note, not the cloned source tree.

## Candidate experience

- The popup appears from the first plausible Pinyin prefix, even before a complete syllable has candidates.
- The first row shows the raw Pinyin currently present in the editor.
- The second row shows up to nine candidates horizontally, for example `1 你好   2 你号   3 拟好`.
- The window uses a light Windows-style surface, dark text, blue Pinyin/accent text, a subtle border, Microsoft YaHei UI/Segoe UI fonts, and no activation.
- The popup is anchored below the captured TSF text range, clamped to the monitor work area, and flips above the range when there is not enough room below.
- A missing or temporarily unavailable text extent falls back to the caret or pointer so candidate feedback is still visible.

## Reliability architecture

`CandidateWindow` owns a dedicated thread and Win32 message loop. The popup `HWND`, font resources, painting, movement, and destruction all live on that thread. The TSF thread sends immutable snapshots through private window messages and never waits for painting. This prevents IDE message-loop behavior from suppressing the popup and avoids cross-thread access to mutable candidate data.

The window class is registered with the module that contains the window procedure, not the editor executable. Destruction posts a close request and joins the worker thread before the in-process COM DLL can unload.

`CandidateUi` continues to expose `ITfCandidateListUIElement` for TSF accessibility and host integration. Its native popup remains the visible fallback even when a host elects to render UI elements itself, because the reported failure is precisely that no useful host-rendered list appears.

## Pinyin prefix behavior

`PinyinEngine::HasReadingPrefix` checks the sorted local dictionary without network access. It keeps the Pinyin bar visible for partial readings such as `n`, `nih`, and `zhongg`, while automatic mode still rejects obvious code shapes. Complete parseability remains required before number-key replacement candidates are offered.

## TSF placement and replacement safety

Placement reads the already captured `ITfRange` through a read-only edit session and copies only a `RECT` and owner `HWND` to the UI thread. COM interface pointers never cross into the UI worker.

Candidate selection still uses the existing write session. Before any deletion or replacement, it verifies both the exact range text and an adjacent, empty caret. Placement failure never weakens this guard and never causes text deletion.

## Testing

- Model tests cover partial-prefix visibility, top-nine numbering, horizontal layout data, and cancellation.
- Dictionary tests cover valid prefixes and code-like invalid strings.
- A real-window test creates the popup, verifies that its `HWND` belongs to another thread, shows it at a known rectangle, checks visibility and horizontal dimensions, then hides it.
- Existing guarded replacement, COM activation, input state, and dictionary tests remain mandatory.
- A demo executable shows a representative candidate popup for human visual inspection without registering or installing the IME.

## Privacy, cleanup, and installation

The UI receives only in-memory snapshots and does not log, persist, or transmit user input. The compact local dictionary remains the only runtime vocabulary. The temporary Microsoft sample clone is removed after the license and provenance are recorded. Development installation advances to a versioned directory so a loaded old DLL is not overwritten; obsolete unlocked dictionaries, helpers, and notices are removed.

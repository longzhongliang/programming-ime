# Microsoft SampleIME provenance

The TSF text-positioning and UI-element lifecycle patterns in this project were adapted from Microsoft's Windows classic SampleIME:

- Upstream repository: <https://github.com/microsoft/Windows-classic-samples>
- Sample path: `Samples/IME/cpp/SampleIME`
- Pinned commit: `77f217b3f89d4dac7864a62cc91ff7b569f26a50`
- License: MIT; the upstream repository license is reproduced in `LICENSE`.

The adapted concepts are the `ITfContextView::GetTextExt` read edit session, `ITfContextView::GetWnd` with the documented `GetFocus` fallback, and the `BeginUIElement` / `UpdateUIElement` / `EndUIElement` lifecycle. No Microsoft Pinyin product source is included, because Microsoft Pinyin is not published as an open-source project.

The legacy SampleIME candidate-window renderer was not copied. Code-First Pinyin uses its own C++20 horizontal Win32/GDI renderer and dedicated UI-thread architecture.

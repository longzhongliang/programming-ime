# Code-First Pinyin IME

A Windows TSF proof-of-concept for programmers: letters are committed to the editor immediately, while locally generated Pinyin candidates are shown separately. A number from `1` to `9` replaces the still-verified Pinyin range; `Tab` and code punctuation continue to the editor; `Esc` only cancels candidates.

## Privacy and safety

- All input processing, the bundled dictionary, and settings stay on the device.
- The IME makes no network requests and stores only the selected input mode in `%LocalAppData%\CodeFirstPinyinIme\settings.json`.
- A candidate replacement is refused if the captured text range or adjacent caret has changed.
- This project is currently a development MVP. Do not distribute an unsigned third-party IME.

## Build

Open an x64 Visual Studio Developer Command Prompt, then run:

```powershell
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Debug
cmake --build build
ctest --test-dir build --output-on-failure
```

This produces `build\CodeFirstPinyinIme.dll`, the local dictionary beside it, and `build\code_first_pinyin_register.exe`.

## Development registration

Windows TSF registration on this machine requires elevation. The command copies the DLL, dictionary, and registration helper to `%ProgramFiles%\CodeFirstPinyinIme\dev`, then registers a Simplified Chinese TSF profile and COM server for the machine. Run it only from an **Administrator** PowerShell prompt.

```powershell
PowerShell -ExecutionPolicy Bypass -File .\scripts\register-dev.ps1 -Action Install
```

Select **Code-First Pinyin IME (Development)** from Windows input settings, then test in Notepad or an IDE. Remove all development registration and copied files with:

```powershell
PowerShell -ExecutionPolicy Bypass -File .\scripts\register-dev.ps1 -Action Uninstall
```

If Windows rejects an unsigned development IME, use the uninstall command above and obtain a suitable code-signing certificate before further testing or distribution.

## Behavior

- Type ASCII letters: the letters enter the editor immediately; valid, high-confidence Pinyin exposes up to nine numbered candidates.
- Press `1`–`9`: a replacement occurs only while the pinyin text and caret still match the captured TSF range.
- Press `Tab` or code punctuation: the editor handles it normally and candidates are cleared.
- Press `Esc`: candidates are cleared without changing editor text.
- Press backtick: toggle automatic/manual candidate mode. The setting stays local.

## WiX package

The WiX v4 source is [installer/CodeFirstPinyin.wxs](installer/CodeFirstPinyin.wxs). With WiX v4 installed, after a successful CMake build run:

```powershell
wix build .\installer\CodeFirstPinyin.wxs -d BuildDirectory=$((Resolve-Path .\build).Path) -o .\build\CodeFirstPinyin.msi
```

The MSI installs per machine below `%ProgramFiles%` and invokes the same elevated registration helper at install/uninstall. Verify the MSI on a disposable development machine before distribution.

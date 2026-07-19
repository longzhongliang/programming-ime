# Code-First Pinyin IME Test Matrix

## Preconditions

- Build succeeds with the x64 Visual Studio developer environment.
- `ctest --test-dir build --output-on-failure` passes.
- The tester has explicitly approved elevated, machine-wide TSF registration.
- Install using `scripts/register-dev.ps1 -Action Install`; use `-Action Uninstall` to recover.

| Host | Scenario | Expected result | Status |
| --- | --- | --- | --- |
| Non-installing demo | Run `build\candidate_window_demo.exe 8000` | A light, non-activating popup shows `nihao` and numbered candidates in one horizontal row | Automated HWND lifecycle plus manual visual check |
| Notepad | Type `nihao`, select `1` | Popup visibly shows `nihao` and horizontal numbered candidates; `你好` replaces only the unchanged range | Registered; pending manual interaction |
| Notepad | Type `n`, then `nih` | Popup appears from the first plausible prefix even before a selectable candidate exists | Pending manual registration |
| Notepad | Enter a reading with 10+ candidates, press `+`, `-`, keypad `+`, keypad `-` | Horizontal popup changes only its nine-item page and shows `第 N 页` navigation hints; first/last boundaries do not type a symbol or wrap | Pending manual registration |
| Notepad | On page 2, press `1`--`9` | The matching candidate from page 2 replaces only the unchanged Pinyin range | Pending manual registration |
| Notepad | Type `zhongguo`, `shurufa`, `wangluo` | Popup offers common words such as `中国`, `输入法`, and `网络`, not only the original demo entry | Registered; pending manual interaction |
| Notepad | Type `ni`, move caret, press `1` | No replacement; digit reaches the editor | Pending manual registration |
| VS Code | Type code then `Tab` | Editor completion receives `Tab`; stale candidates clear | Pending manual registration |
| Visual Studio | Type `foo_bar`, `Esc` | Code-like text has no automatic candidates; `Esc` changes no editor text | Pending manual registration |
| JetBrains IDE | Type Pinyin, then code punctuation | Punctuation reaches IDE and clears candidate state | Pending manual registration |
| Any host | Press backtick, type valid Pinyin | Mode changes locally; settings remain below `%LocalAppData%` | Pending manual registration |

## Automated evidence

The current build runs seven CTest executables: input-state, pure candidate paging, Pinyin engine cursor, guarded replacement, candidate UI/settings, real candidate-window lifecycle, and TSF COM activation. The automated suite verifies stable second-page results and termination, boundary key decisions and current-page digit mapping, page-status text, common dictionary entries, partial prefixes, stale-range rejection, letter-case handling, and DLL activation.

## Recovery

If the profile does not load, run:

```powershell
PowerShell -ExecutionPolicy Bypass -File .\scripts\register-dev.ps1 -Action Uninstall
```

Then restart the affected editor. The script deletes only Code-First Pinyin development directories below `%ProgramFiles%\CodeFirstPinyinIme` and the matching TSF profile/CLSID. A DLL currently mapped by a host is left temporarily until that host exits; running the script again removes it.

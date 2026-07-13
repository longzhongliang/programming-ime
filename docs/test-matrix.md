# Code-First Pinyin IME Test Matrix

## Preconditions

- Build succeeds with the x64 Visual Studio developer environment.
- `ctest --test-dir build --output-on-failure` passes.
- The tester has explicitly approved elevated, machine-wide TSF registration.
- Install using `scripts/register-dev.ps1 -Action Install`; use `-Action Uninstall` to recover.

| Host | Scenario | Expected result | Status |
| --- | --- | --- | --- |
| Notepad | Type `nihao`, select `1` | ASCII is committed immediately; candidate `你好` replaces only the unchanged range | Pending manual registration |
| Notepad | Type `ni`, move caret, press `1` | No replacement; digit reaches the editor | Pending manual registration |
| VS Code | Type code then `Tab` | Editor completion receives `Tab`; stale candidates clear | Pending manual registration |
| Visual Studio | Type `foo_bar`, `Esc` | Code-like text has no automatic candidates; `Esc` changes no editor text | Pending manual registration |
| JetBrains IDE | Type Pinyin, then code punctuation | Punctuation reaches IDE and clears candidate state | Pending manual registration |
| Any host | Press backtick, type valid Pinyin | Mode changes locally; settings remain below `%LocalAppData%` | Pending manual registration |

## Automated evidence

The current build runs four CTest executables: input-state, Pinyin engine, guarded replacement, and candidate UI/settings. The automated suite verifies that stale text/caret ranges reject replacements and that candidate UI state never changes committed text.

## Recovery

If the profile does not load, run:

```powershell
PowerShell -ExecutionPolicy Bypass -File .\scripts\register-dev.ps1 -Action Uninstall
```

Then restart the affected editor. The script deletes only `%ProgramFiles%\CodeFirstPinyinIme\dev` and the matching TSF profile/CLSID.

# Code-First Pinyin IME Implementation Plan

> **For Claude:** REQUIRED SUB-SKILL: Use `executing-plans` to implement this plan task-by-task.

**Goal:** Produce an installable Windows TSF IME MVP that immediately commits ASCII code input and safely replaces recognized pinyin with a numbered Chinese candidate.

**Architecture:** A C++20/Win32 in-proc COM DLL hosts the TSF text service. Pure logic—pinyin segmentation, intent classification and the direct-commit state machine—is a testable static library; the TSF layer adapts key events and guarded edit sessions.

**Tech Stack:** C++20, Win32/COM, Text Services Framework (`msctf.h`, `ctffunc.h`), CMake/CTest, a small in-tree test runner, WiX Toolset, Windows SDK.

> The first build environment has no preinstalled Catch2 and should not require a network download to run core tests. The MVP therefore uses a tiny in-tree test runner; it can be replaced with Catch2 later without changing production interfaces.

---

### Task 1: Create the CMake solution and pure core test target

**Files:**
- Create: `CMakeLists.txt`
- Create: `src/core/input_state.h`
- Create: `src/core/input_state.cpp`
- Create: `tests/core/input_state_tests.cpp`

**Step 1:** Write failing tests for letter accumulation, `Esc`, symbol flush, and `Tab` passthrough.

**Step 2:** Run `ctest --test-dir build --output-on-failure`; expect the new tests to fail before implementation.

**Step 3:** Implement a small deterministic state machine returning `PassThrough`, `RefreshCandidates`, `SelectCandidate`, or `CancelCandidates`.

**Step 4:** Re-run CTest; expect pass.

**Step 5:** Commit `feat(core): add direct-input state machine`.

### Task 2: Add pinyin parsing and code-intent classification

**Files:**
- Create: `src/core/pinyin_engine.h`
- Create: `src/core/pinyin_engine.cpp`
- Create: `src/core/intent_classifier.h`
- Create: `src/core/intent_classifier.cpp`
- Create: `assets/pinyin_mvp.tsv`
- Create: `tests/core/pinyin_engine_tests.cpp`

**Step 1:** Add failing tests for `nihao → 你好`, invalid strings, camelCase, underscores, URLs, and adjacent digits.

**Step 2:** Implement maximum-frequency segmentation over the bundled, read-only TSV dictionary and deterministic top-nine ranking.

**Step 3:** Implement conservative automatic-mode confidence rules; manual mode bypasses only the code-style heuristic, not dictionary validation.

**Step 4:** Run all core tests; expect pass.

**Step 5:** Commit `feat(core): add local pinyin candidates and intent rules`.

### Task 3: Implement TSF activation, key handling, and guarded replacement

**Files:**
- Create: `src/tsf/text_service.h`
- Create: `src/tsf/text_service.cpp`
- Create: `src/tsf/edit_session.h`
- Create: `src/tsf/edit_session.cpp`
- Create: `src/tsf/class_factory.cpp`
- Create: `src/tsf/guids.h`
- Create: `tests/tsf/guarded_replacement_tests.cpp`

**Step 1:** Add unit seams with fakes for a text range and assert replacement is rejected after text/caret changes.

**Step 2:** Implement `ITfTextInputProcessorEx` activation/deactivation and key-event sink registration.

**Step 3:** Commit ASCII letters through a TSF edit session and capture a validated replacement range.

**Step 4:** On `1`–`9`, replace only when the current range still contains the captured pinyin and caret remains adjacent; otherwise pass the key through.

**Step 5:** Run unit tests and build the DLL. Commit `feat(tsf): add guarded direct-commit replacement`.

### Task 4: Add numbered candidate UI and modes

**Files:**
- Create: `src/tsf/candidate_ui.h`
- Create: `src/tsf/candidate_ui.cpp`
- Create: `src/tsf/settings.h`
- Create: `src/tsf/settings.cpp`
- Create: `tests/tsf/candidate_ui_tests.cpp`

**Step 1:** Write tests for only showing candidates with high confidence and for `Esc` never changing the text.

**Step 2:** Implement `ITfCandidateListUIElement`; expose a numbered top-nine list and update it after each letter.

**Step 3:** Implement backtick mode toggle and a local JSON settings store below `%LocalAppData%`.

**Step 4:** Run unit tests and manual smoke tests in Notepad and VS Code.

**Step 5:** Commit `feat(tsf): add candidate UI and mode settings`.

### Task 5: Register, package, and document the MVP

**Files:**
- Create: `installer/CodeFirstPinyin.wxs`
- Create: `scripts/register-dev.ps1`
- Create: `README.md`
- Create: `docs/test-matrix.md`

**Step 1:** Add a development registration script with explicit unregister action and no automatic elevation bypass.

**Step 2:** Create WiX packaging for the DLL, language profile, assets, and uninstall entries.

**Step 3:** Document build prerequisites, signing requirement, activation, privacy, and recovery/uninstall steps.

**Step 4:** Execute the acceptance scenarios in Notepad, VS Code, Visual Studio, and a JetBrains IDE; record results in the test matrix.

**Step 5:** Run a clean package build and commit `docs: add installation and compatibility guidance`.

## Verification commands

```powershell
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Debug
cmake --build build
ctest --test-dir build --output-on-failure
```

Do not distribute an unsigned third-party IME. Package signing and Windows registration must be completed on the target machine with a suitable code-signing certificate.

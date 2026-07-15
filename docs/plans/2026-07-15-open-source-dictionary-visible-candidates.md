# Open-source Dictionary and Visible Candidates Implementation Plan

> **For Claude:** REQUIRED SUB-SKILL: Use superpowers:executing-plans to implement this plan task-by-task.

**Goal:** Replace the demonstration dictionary with a bundled, attribution-preserving open-source Pinyin dictionary and always show numbered candidates in a non-activating native popup.

**Architecture:** Build a compact, deterministic runtime TSV from pinned rime-ice data, retaining the 100,000 highest-frequency base entries plus the full 8105-character table and bundling the GPL-3.0 license/provenance. Index the runtime entries by reading instead of scanning the whole dictionary. Retain the TSF UI element for hosts that render it, but add a Win32 popup fallback owned by `CandidateUi`; it renders the current preedit and candidates `1` through `9` without taking keyboard focus.

**Tech Stack:** C++20, Win32 user32/gdi32, Windows TSF, CMake/CTest, rime-ice dictionary (GPL-3.0-only).

---

### Task 1: Build and identify the open-source dictionary

**Files:**
- Create: `tools/build_rime_ice_dictionary.py`
- Create: `assets/pinyin_open_source.tsv`
- Create: `third_party/rime-ice/LICENSE`
- Create: `third_party/rime-ice/SOURCE.md`
- Create: `docs/third-party-notices.md`
- Modify: `README.md`

**Step 1: Obtain a pinned upstream revision and preserve its license files**

Run: fetch rime-ice commit `3a543652a42c21904c62bd881d65e987600f0722`, then run `python tools/build_rime_ice_dictionary.py --base .../base.dict.yaml --characters .../8105.dict.yaml --output assets/pinyin_open_source.tsv --commit 3a543652a42c21904c62bd881d65e987600f0722`

Expected: one compact runtime TSV is created and the unused upstream clone is removed.

**Step 2: Record revision, provenance, and redistribution notice**

Document the upstream URL, exact commit ID, GPL-3.0-only license, and the local bundle location.

**Step 3: Verify the vendor data is not accidentally treated as source code**

Run: inspect `third_party/rime-ice/SOURCE.md` and the generated TSV header.

Expected: a stable commit ID is recorded in the notice.

### Task 2: Parse the Rime dictionary locally

**Files:**
- Modify: `src/core/pinyin_engine.h`
- Modify: `src/core/pinyin_engine.cpp`
- Modify: `tests/core/pinyin_engine_tests.cpp`
- Modify: `CMakeLists.txt`

**Step 1: Write failing parser tests**

Add tests for indexed lookup and common entries from the compact TSV. Assert frequency ordering remains deterministic and unrelated readings do not affect results.

**Step 2: Run the focused test**

Run: `ctest --test-dir build -R pinyin_engine_tests --output-on-failure`

Expected: FAIL until parser support is implemented.

**Step 3: Implement the minimal parser extension**

Build an exact-reading index while loading TSV. Dynamic programming probes only possible reading substrings instead of iterating over all dictionary entries.

**Step 4: Bundle the pinned dictionary with the DLL**

Copy `pinyin_open_source.tsv`, its GPL license, and provenance beside the DLL during build and install; use the compact dictionary as the runtime source.

**Step 5: Re-run focused tests**

Run: `ctest --test-dir build -R pinyin_engine_tests --output-on-failure`

Expected: PASS.

### Task 3: Create a testable candidate-popup model

**Files:**
- Create: `src/tsf/candidate_window.h`
- Create: `src/tsf/candidate_window.cpp`
- Modify: `tests/tsf/candidate_ui_tests.cpp`
- Modify: `CMakeLists.txt`

**Step 1: Write failing model tests**

Assert that a visible model exposes the current untoned preedit and numbered rows `1. 你好`, `2. 你号`; assert `Cancel` clears both.

**Step 2: Run focused test**

Run: `ctest --test-dir build -R candidate_ui_tests --output-on-failure`

Expected: FAIL until the model exists.

**Step 3: Implement the model and native popup shell**

Create a non-activating `WS_POPUP` window with `WS_EX_NOACTIVATE | WS_EX_TOPMOST | WS_EX_TOOLWINDOW`. Paint a high-contrast preedit line and up to nine numbered candidates; position at the native caret when available and fall back to pointer location. Do not accept mouse or keyboard focus.

**Step 4: Re-run focused test**

Run: `ctest --test-dir build -R candidate_ui_tests --output-on-failure`

Expected: PASS.

### Task 4: Connect the popup to TSF candidate state

**Files:**
- Modify: `src/tsf/candidate_ui.h`
- Modify: `src/tsf/candidate_ui.cpp`
- Modify: `src/tsf/text_service.h`
- Modify: `src/tsf/text_service.cpp`
- Modify: `tests/tsf/candidate_ui_tests.cpp`

**Step 1: Add a failing integration-level model test**

Assert that `CandidateUiModel` provides the current preedit and matching numbered selection order.

**Step 2: Implement the connection**

Pass the pending Pinyin string into `CandidateUi::Update`, update both the native popup and TSF UI element, and hide both on `Esc`, code punctuation, `Tab`, failed replacement, and deactivation.

**Step 3: Verify the focused suite**

Run: `ctest --test-dir build -R candidate_ui_tests --output-on-failure`

Expected: PASS.

### Task 5: Build, register, and manually verify

**Files:**
- Modify: `docs/test-matrix.md`
- Modify: `README.md`

**Step 1: Build and run all tests**

Run: `cmake --build build && ctest --test-dir build --output-on-failure`

Expected: every CTest passes.

**Step 2: Refresh the approved development installation**

Run elevated: `scripts/register-dev.ps1 -Action Install -BuildDirectory build`

Expected: DLL, Rime data, license, and helper are installed and the TSF profile remains enabled.

**Step 3: Perform manual smoke tests**

In Notepad and VS Code, enter `zhongguo`, `shurufa`, and `nihao`; verify the popup shows each preedit and numbers, and verify `1` selects the displayed first candidate while `Tab` passes through. Record results in the matrix.

**Step 4: Commit and push**

Run: `git add ... && git commit -m "feat(ime): add open dictionary and visible candidates" && git push origin main`

Expected: clean worktree and pushed commit.

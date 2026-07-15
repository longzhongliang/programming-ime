# Horizontal Candidate Window Implementation Plan

> **For Claude:** REQUIRED SUB-SKILL: Use superpowers:executing-plans to implement this plan task-by-task.

**Goal:** Deliver a reliably visible, horizontal Microsoft Pinyin-style candidate popup anchored to the protected TSF text range.

**Architecture:** Keep TSF and candidate selection on the text-service thread, copy model/rectangle snapshots to a dedicated Win32 UI thread, and retain the existing guarded write session for replacement. Adapt only the MIT SampleIME lifecycle and `GetTextExt` patterns; use a new compact renderer.

**Tech Stack:** C++20, Win32/GDI, Windows TSF/COM, CMake/Ninja, MSVC, CTest.

---

### Task 1: Specify partial Pinyin and horizontal model behavior

**Files:**
- Modify: `tests/core/pinyin_engine_tests.cpp`
- Modify: `tests/tsf/candidate_ui_tests.cpp`
- Modify: `src/core/pinyin_engine.h`
- Modify: `src/core/pinyin_engine.cpp`
- Modify: `src/tsf/candidate_window.h`
- Modify: `src/tsf/candidate_window.cpp`

1. Add failing tests that plausible prefixes (`n`, `nih`, `zhongg`) are recognized and code-like strings are not.
2. Add a failing model test that a nonempty plausible preedit can be visible with zero candidates.
3. Run `cmake --build build` and `ctest --test-dir build -R \"pinyin_engine_tests|candidate_ui_tests\" --output-on-failure`; confirm the new assertions fail.
4. Implement `HasReadingPrefix` with a sorted-range lookup and update model visibility/top-nine behavior.
5. Re-run the focused tests and confirm they pass.

### Task 2: Move the candidate HWND to a dedicated UI thread

**Files:**
- Add: `tests/tsf/candidate_window_tests.cpp`
- Modify: `src/tsf/candidate_window.h`
- Modify: `src/tsf/candidate_window.cpp`
- Modify: `CMakeLists.txt`

1. Add a Windows test that waits for a real hidden `HWND`, verifies its thread differs from the caller, shows a model at a fixed anchor, verifies visible width exceeds height, then hides it.
2. Run the new test and confirm it fails with the current caller-thread implementation.
3. Implement lazy worker startup, message-queue readiness, module-correct class registration, snapshot posting, resource ownership, bounded diagnostic waits, shutdown, and thread join.
4. Render a two-row light popup with candidates in one horizontal row and monitor-aware placement.
5. Run the new and existing UI tests.

### Task 3: Anchor the popup to the protected TSF range

**Files:**
- Modify: `src/tsf/edit_session.h`
- Modify: `src/tsf/edit_session.cpp`
- Modify: `src/tsf/candidate_ui.h`
- Modify: `src/tsf/candidate_ui.cpp`
- Modify: `src/tsf/text_service.cpp`

1. Add a read-only TSF edit session that calls `ITfContextView::GetTextExt` for the captured range and returns a copied rectangle plus owner window, with focused-window fallback.
2. Make `CandidateUi::Update` accept an optional anchor snapshot and forward it to its worker window.
3. In `TextService::update_candidates`, load local candidates, distinguish plausible prefix visibility from complete candidate availability, and request the protected range extent.
4. Keep replacement guard logic unchanged and ensure placement failures only use the non-destructive fallback position.
5. Build and run the guarded replacement and COM activation tests.

### Task 4: Add a non-installing visual demo and upstream attribution

**Files:**
- Add: `tools/candidate_window_demo.cpp`
- Add: `third_party/microsoft-sample-ime/LICENSE`
- Add: `third_party/microsoft-sample-ime/SOURCE.md`
- Modify: `CMakeLists.txt`
- Modify: `docs/third-party-notices.md`
- Modify: `README.md`

1. Add a demo that shows `nihao` and representative candidates for several seconds without registering the IME.
2. Copy the Microsoft repository MIT license and record the pinned commit and adapted source areas.
3. Copy those notices beside the build output.
4. Build and run the demo, capture the visible window, and inspect that it is a horizontal one-line candidate list.

### Task 5: Version installation and verify the complete product

**Files:**
- Modify: `scripts/register-dev.ps1`
- Modify: `installer/CodeFirstPinyin.wxs`
- Modify: `docs/test-matrix.md`

1. Advance the development install directory and MSI version to `0.3.0`; mark prior versioned roots obsolete while preserving locked DLL handling.
2. Add Microsoft notice files to the development bundle and WiX feature.
3. Find Visual Studio with `vswhere`, enter the x64 environment through `VsDevCmd.bat`, configure, build, and run all CTest tests.
4. Run the demo only; do not install or register the IME without explicit elevation approval.
5. Remove the verified temporary Microsoft clone and confirm it no longer exists.
6. Review `git diff`, commit the scoped change, and push `main` to the private repository.

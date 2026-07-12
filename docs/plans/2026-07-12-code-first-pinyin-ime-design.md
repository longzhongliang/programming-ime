# Code-First Pinyin IME — Design and Implementation Plan

## Goal

Build a Windows desktop custom IME that keeps code-oriented ASCII input immediate while offering pinyin candidates for the immediately preceding alphabetic sequence. Selecting candidate `1`–`9` replaces the already-committed pinyin text; `Tab` always remains available to the editor.

## Validated interaction contract

| Input | Result |
| --- | --- |
| `nihao` | Every ASCII letter is immediately committed to the focused editor; a candidate list may show `你好`, etc. |
| `1`–`9` with a valid visible candidate list | Replace the tracked pinyin range with that candidate. |
| `1`–`9` without a valid candidate list | Commit the digit normally. |
| Non-ASCII-letter code key such as `(`, `_`, `=`, `,`, `/` | Commit exactly that ASCII key and dismiss the current candidate list. |
| `Tab` | Never intercepted; always passed to the editor. |
| `Esc` | Dismiss candidates without changing already-committed text. |
| `` ` `` | Toggle between automatic recognition and manual-pinyin mode. |

The IME profile remains in Chinese mode. Only pure alphabetic sequences are eligible for pinyin analysis; all punctuation and symbols use ASCII output. In automatic mode, candidate recognition uses pinyin segmentation plus code-style signals (camelCase, `_`, adjacent digits, URLs and paths). A selection digit is intentionally preferred over a literal digit only while a high-confidence candidate list is active. The user can press `Esc` before a literal digit in an ambiguous sequence such as `li1`.

## Requirements

### Functional

- Register an installable Windows TSF text service and Chinese language profile.
- Commit ASCII letters immediately—do not create a TSF composition for raw pinyin.
- Track the exact committed range eligible for replacement and verify it immediately before replacement.
- Provide numbered pinyin candidates, manual/automatic modes, and safe cancellation.
- Store preferences and a local user dictionary only; never send typed text to the network.

### Non-functional

- Candidate refresh p95 under 10 ms for a 32-character input sequence; key handling must never block the editor UI.
- If an application lacks the needed TSF context/range lock, pass every key through unchanged.
- Support Windows 10/11 desktop editors first; test VS Code, Visual Studio, and JetBrains IDEs.
- Produce no telemetry by default and keep all dictionaries/settings under `%LocalAppData%`.
- Use signed release binaries before distribution, as Windows requires third-party IMEs to be signed.

## Architecture

```text
Keyboard event
    │
    ▼
TSF Text Service (C++/Win32 DLL)
    ├── KeyEventSink ──► DirectCommitController ──► TSF edit session / editor
    ├── InputStateMachine ──► IntentClassifier ──► PinyinEngine ──► CandidateModel
    └── Candidate UI element / popup ──────────────────────────────────────────┘
                                 │
                                 ▼
                     PreferenceStore + local dictionary
```

The text service implements `ITfTextInputProcessorEx` for activation and TSF key-event handling. It represents candidates through `ITfCandidateListUIElement` (and the integratable candidate-list interface where supported) so host applications can render an appropriate UI. Replacement occurs in a synchronous TSF read/write edit session only after the tracked range still equals the original pinyin and the selection/caret is valid. Failure means pass through and clear state—never attempt a best-effort delete.

### Key decisions

#### ADR-001: Native TSF text service over an IDE extension

**Status:** Accepted

**Decision:** Build a C++20 Win32 COM DLL using TSF rather than a VS Code/JetBrains-specific extension.

**Why:** The desired behavior must work at the text-input layer and cannot be made consistent across editors with a single IDE extension. TSF supplies activation, edit sessions, candidate UI integration and language-profile registration.

**Trade-off:** COM registration, signing, and test setup are more involved than an editor plug-in. The first release targets Windows desktop applications only.

#### ADR-002: Direct commit plus guarded range replacement

**Status:** Accepted

**Decision:** Commit letters immediately, remember a TSF range, and replace only after checking both range contents and caret validity.

**Why:** It gives editor completion engines visibility into the raw letters while preventing stale state from deleting unrelated code.

**Trade-off:** This deliberately differs from normal IME composition and requires conservative failure behavior in editors that mutate text automatically.

#### ADR-003: Local deterministic pinyin engine for MVP

**Status:** Accepted

**Decision:** Bundle a compact pinyin syllable/phrase dictionary and rank candidates locally; postpone cloud ranking and learning sync.

**Why:** Keeps keystrokes private, makes latency predictable, and avoids a service dependency.

**Trade-off:** Initial conversion quality is lower than mature commercial IMEs; user dictionary and frequency learning are later increments.

## Failure and safety rules

| Failure | Required behavior |
| --- | --- |
| No TSF context/range lock | Pass key through; do not show candidates. |
| Editor changed tracked text or caret | Discard candidate state; do not replace text. |
| Dictionary cannot parse sequence | Show no candidates; commit keys normally. |
| Candidate UI failure | Keep direct input working and log only an opt-in local diagnostic. |
| DLL activation/deactivation | Release sinks, ranges and UI elements deterministically. |

## Test acceptance scenarios

- `nihao` is visible to the editor before selection; selecting `1` yields `你好` in the same location.
- `Tab` is received by the host editor with candidates visible.
- In `li1`, `1` selects a candidate; `Esc`, then `1`, yields literal `li1`.
- `port3000`, `user_id`, `getUser`, `https://x`, and `a.b` keep literal ASCII digits/symbols and do not produce unsafe replacement.
- If an editor completion changes the buffered text, candidate selection changes nothing.

## References

- [Microsoft: Input Method Editors](https://learn.microsoft.com/en-us/windows/apps/develop/input/input-method-editors)
- [Microsoft: Text Services Framework](https://learn.microsoft.com/en-us/windows/win32/api/_tsf/)
- [Microsoft: ITfCandidateListUIElement](https://learn.microsoft.com/en-us/windows/win32/api/msctf/nn-msctf-itfcandidatelistuielement)


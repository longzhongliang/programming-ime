# Candidate Pagination Design

## Goal

Expose every ranked Pinyin candidate in stable nine-item pages without changing
the editor's protected Pinyin range while navigating. The TSF layer retains
only the current page; it never requests a fixed top-N result set.

## Engine contract

`PinyinEngine::StartLookup(reading)` creates a `PinyinCandidateCursor` for one
immutable reading. `NextPage(page_size)` returns the next contiguous ranked
page and a `has_more` flag. The cursor owns its ranking snapshot and advances
only after a page is returned, so repeated calls neither re-run lookup nor
change the order. Candidates are sorted by score descending, then UTF-8 text
ascending, and duplicate text is removed before paging.

`Lookup(reading, limit)` remains a compatibility convenience wrapper over a
fresh cursor. The UI uses only the cursor API.

## TSF state and key rules

`CandidatePageState` is a platform-independent state machine. It records the
zero-based current page, whether a prior/next page is available, and maps a
key to select, previous, next, or pass-through. It is reset for each new
lowercase Pinyin letter and is never changed by `Esc`, `Tab`, or code symbols.

TextService keeps one engine cursor plus the current nine candidates. `+`
(main and keypad) advances once, `-` retreats using cached prior pages, and
both keys are eaten at their boundaries while candidate input is active.
Digits 1--9 select from the current page. Navigation changes only the UI
snapshot: it neither commits nor replaces the protected editor range.

## UI

The existing horizontal popup keeps a single compact candidate row. Page
navigation remains available through `+` and `-` without on-window labels, so
those symbols retain their normal code-editor meaning outside candidate input.
The TSF candidate UI reports a single current page because it intentionally
exposes only the current page to host UI services.

## Safety

Selection continues to call `ReplaceCapturedPinyin`, which verifies both the
unchanged text and adjacent caret before replacement. Pagination never invokes
replacement. Uppercase code-sequence handling remains in InputState and is
covered by regression tests.

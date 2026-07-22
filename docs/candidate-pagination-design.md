# Candidate Pagination Design

## Goal

Expose every ranked Pinyin candidate in stable nine-item pages without changing
the editor's protected Pinyin range while navigating. The TSF layer retains
only the current page; it never requests a fixed top-N result set.

## Engine contract

`PinyinEngine::StartLookup(reading)` creates a `PinyinCandidateCursor` for one
immutable reading. The cursor builds a small reading lattice, then performs an
exact best-first K-path search. `NextPage(page_size)` expands only enough states
to return the next contiguous ranked page plus one look-ahead candidate for the
`has_more` flag. It never materializes the full Cartesian product of segmented
readings. Candidates are sorted by score descending, then UTF-8 text ascending,
and duplicate text is suppressed across pages.

Each frontier state carries the best possible score and lexical completion of
its suffix. This preserves global stable ordering, including score ties, while
keeping synchronous work proportional to the pages actually consumed.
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

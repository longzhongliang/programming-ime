# Candidate Pagination Implementation Plan

1. Add failing engine-cursor tests for page two, ranking ties, deduplication,
   and end-of-results.
2. Add a pure `CandidatePageState` plus tests for reset, boundaries, digit
   mapping, and pass-through when inactive.
3. Implement the engine cursor and page state, preserving `Lookup` compatibility.
4. Wire TextService to cache only fetched pages, consume main/keypad `+` and
   `-`, and preserve guarded replacement and letter-case behavior.
5. Extend the horizontal candidate model/window with page status and test it.
6. Configure and build under VS 2026 x64, run all CTest cases, inspect diffs,
   then commit, push, open/merge a PR, and install a new versioned dev DLL.

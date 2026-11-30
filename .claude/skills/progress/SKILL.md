---
name: progress
description: Check my progress against docs/ROADMAP.md, verify it from the repo (build, tests, git log), and append a dated entry to docs/PROGRESS.md. Use when I type /progress or ask "how am I tracking?".
---

# Progress check

Verify progress from evidence, not from what I say. Do not change any code.

1. Read `docs/ROADMAP.md` and the last entry of `docs/PROGRESS.md` (create the file if missing, with a `# Progress log` heading).
2. Gather evidence:
   - `git log --since="7 days ago" --oneline` and `git diff --stat` since the last logged entry
   - Build and run tests: `cmake -S . -B build && cmake --build build && ctest --test-dir build --output-on-failure`; record pass/fail counts
   - List which `OrderBook` features exist (grep `include/` and `src/`) and which have tests in `tests/`
3. Compare with ROADMAP.md: for each item due on or before today, mark it **done** (code exists and its tests pass), **partial**, or **not started**. Only tick a box in ROADMAP.md when the tests prove it.
4. Ask me two quick questions: which Tour of C++ chapter I'm on, and what blocked me this week.
5. Append to `docs/PROGRESS.md`:

```
## YYYY-MM-DD
- Tests: X passing / Y total
- Done: ...
- Behind: ... (days behind the checkpoint date)
- Reading: chapter N
- Blockers: ...
- Next 3 tasks: ...
```

6. Reply in under 10 lines: on track or behind, the single most important next task, and one concept to revise based on the code you saw.

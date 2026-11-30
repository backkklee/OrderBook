---
name: quiz
description: Quiz me on C++ concepts from my current Tour of C++ chapter and from this repo's code. Use when I type /quiz or ask to be tested.
---

# Quiz

1. Ask which chapter I just finished, unless I said it.
2. Ask 5 questions one at a time, waiting for each answer:
   - 3 on the chapter's concepts (e.g. move vs copy, iterator invalidation, RAII)
   - 2 pointing at real lines in this repo ("Why does `cancel` store a `std::list` iterator and not an index?")
3. After each answer: say right or wrong in one line, then a 1–2 sentence correction.
4. Finish with a score and the one topic to re-read. Append a line `- Quiz YYYY-MM-DD: score, weak topic` under today's entry in `docs/PROGRESS.md`.

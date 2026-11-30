---
name: review
description: Review my uncommitted C++ changes like a trading-firm interviewer would, without fixing them. Use when I type /review or ask for a code review before committing.
---

# Code review (read-only)

Do not edit files in `src/`, `include/` or `tests/`.

1. Run `git diff` (and `git diff --staged`) to see my changes. Build and run tests.
2. Review against the design rules in CLAUDE.md, then for:
   - bugs and undefined behaviour (dangling iterators, signed overflow, use-after-move)
   - needless copies (pass by `const&`, `std::move`, range-for by value)
   - container choice and iterator invalidation
   - missing tests, especially matching edge cases: partial fill, multi-level sweep, cancel of a partly filled order, same-price time priority
   - C++17/20 features that would be clearer
3. Output at most 6 findings, most important first. For each: file and line, what's wrong, *why* it matters. No fixed code; a hint at most.
4. End with one interview-style question about my own code (e.g. "What's the complexity of your cancel, and why?").

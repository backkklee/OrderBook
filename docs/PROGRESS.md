# Progress log

## 2026-11-30
- Reading: A Tour of C++, finished chapter 5 (page 80)
- Code: repo not started yet
- Next 3 tasks: set up environment and repo skeleton; `Order` type with tests; `OrderBook::add()`

## 2026-11-30 (evening check)
- Tests: 0 passing / 0 total (CMake configure fails: `target_include_directories` before the target exists)
- Done: CMake 3.28, Ninja, gdb installed; Zone.Identifier files removed; branch renamed to `main`; `.gitignore`; first commit
- Partial: Mon item. Skeleton has `include/orderbook/` and `src/orderbook.cpp` (empty), no `tests/` yet, CMakeLists started
- Behind: 0 days on the code plan. Reading is at risk: 5 chapters (9–14) left before the 2026-12-04 checkpoint
- Reading: finished ch 6, reading ch 9 (skipped 7–8)
- Blockers: part-time work; about 30–40 h/week available
- Next 3 tasks: finish CMakeLists (library + GoogleTest + ctest) with one passing test; `Order` type with tests; `OrderBook::add()`

## 2026-12-02
- Tests: 5 passing / 5 total (clean rebuild, no warnings, ASan+UBSan on)
- Done: Mon skeleton (CMake + GoogleTest + `orderbook_options` with warnings/sanitizers, commit 350b0d6); Tue `Order` type: `enum class Side`, int64 ticks, validating constructor, private members + const getters, 5 tests (41a5f65); clang-format + VS Code config (43f06b2)
- Behind: 1 day on the weekly plan (Wed `add()`/`best_bid()`/`best_ask()` not started). Reading at risk for the 2026-12-04 checkpoint: ch 9–14 left
- Reading: still on ch 9 (Containers)
- Blockers: none reported
- Concepts covered: CMake targets and PRIVATE/PUBLIC/INTERFACE, INTERFACE library for flags, sanitizers at compile and link time, class invariants, member initializer lists, ctor throw skips destructor, `using namespace std` pitfalls
- Next 3 tasks: `OrderBook::add()` + `best_bid()`/`best_ask()` tests first; `cancel(id)` via id → list iterator map; finish Tour ch 9 (needed for `std::map`/`std::list` choices)

## 2026-12-08
- Tests: 14 passing / 14 total at commit 283f2d5 (7 Dec). Cancel tests written on 8 Dec, red as expected (no `cancel` yet). On 9 Dec: 26 passing / 26 + 1 disabled, uncommitted
- Done: Wed item. `OrderBook` with `add`, `best_bid`/`best_ask` (`std::optional`), `next_to_fill(Side)`; bids `std::map` with `std::greater`, levels `std::list<Order>`; `add(Order)` by value + `std::move` (283f2d5). Crossing-order test (rests until matching), `DISABLED_FillOrder` for Friday. Cancel/duplicate-id tests (8 Dec); `cancel` + `ids_` map implemented 9 Dec
- Behind: about 5 days on the weekly plan (Wed item landed 7 Dec; Thu cancel 9 Dec; Fri matching and Sat refactor/push not started). 2026-12-04 checkpoint missed (Tour not finished). 2026-12-18 checkpoint (core book + ITCH replay) at high risk
- Reading: still on ch 9 (Containers)
- Blockers: time off (going out)
- Concepts covered: value categories, `std::move` is a cast, sink parameters, use-after-move, iterator invalidation (list vs vector), `find` vs `operator[]`, `?:` needs one type, generic lambdas, lambda return type deduction, strong exception guarantee, ASan limits
- Design doc: `docs/DESIGN.md` entries 1–16 and 18–20 filled as NOTES (Claude's summary of discussions); rewrite in own words pending
- Next 3 tasks: commit cancel; exception-safe `add` + `assert` in `cancel`; matching (design entry 17 first, then tests)

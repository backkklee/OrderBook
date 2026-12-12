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

## 2026-12-13
- Tests: 48 passing / 48 total (clean build, no warnings, ASan+UBSan on; 10 `Order` + 38 `OrderBook`)
- Done:
  - Thu `cancel(id)`: hash map id → list iterator, unknown id → `false`, `noexcept` (b0957fb)
  - strong exception guarantee in `add` (`try_emplace` + rollback), `assert` on the invariant in `cancel` (450dce5)
  - Fri matching: `Order::fill` (8b6a171); strictly increasing ids via `last_id_` (edce7f5); private `remove_order` helper shared by `cancel` and matching (fab717c); price-time matching with partial fills, multi-level sweeps, `Trade` records, one loop for both sides via `key_comp` (9093e60). Tests were written first and committed red (fc82ee8)
  - DESIGN.md: entries 17 (matching) and 21 (exception safety) REVIEWED in own words; entry 22 (order ids) added; entry 15 superseded
- Behind:
  - the weekly plan's Thu/Fri items landed on 13 Dec, about 7–9 days late
  - Sat items: pushed to GitHub (13 Dec). Refactor (`namespace orderbook`) and README update not started
  - milestone 1 still lacks `modify`
  - 2026-12-18 checkpoint (core book + ITCH replay) is 5 days away with ITCH not started: very likely missed
- Reading: chapter 12+ (Tour of C++ nearly finished)
- Blockers: stuck on concepts. Matching, exception safety and iterator lifetimes took several review rounds
- Concepts covered: strong vs basic guarantee, reserve/commit/rollback, `try_emplace`, structured bindings, `[[maybe_unused]]`, `noexcept`, `assert` vs throw, dangling iterators after `erase`, abbreviated function templates, `using` type aliases, `key_comp`, aggregates + defaulted `operator==`, C++20 parenthesised aggregate init (`emplace_back`), `ASSERT_` vs `EXPECT_`, stale ctest binary after a failed build
- Next 3 tasks: README update + `namespace orderbook`; `modify` (design entry first: is it cancel + add, losing time priority, or an in-place quantity reduction that keeps it?); replan the 18 Dec checkpoint and start the ITCH 5.0 parser (message framing and Add/Delete/Execute messages first)

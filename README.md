# Order Book Engine

A limit order book and matching engine in modern C++ (C++20), built as a step towards low-latency
trading systems. It is correct first: every feature is test-driven and runs under AddressSanitizer
and UndefinedBehaviorSanitizer. It is fast second: a measured optimisation pass is planned.

**Status:** milestone 1 (core book) is nearly complete. 48 unit tests pass, with no warnings and the sanitizers on.

## Features

- **Add** limit orders. Prices are integer ticks (`int64_t`), never floating point.
- **Price-time priority matching:** an incoming order trades against the best opposite price first, and within a
  price, against the oldest order. It supports partial fills, multi-level sweeps and an equal-price cross.
  Any leftover quantity rests in the book.
- **Trade records:** `add` returns every fill (buy id, sell id, price, quantity, time).
  The trade price is the resting order's price.
- **Cancel by id** in O(1) on average, through a hash map from id to the order's position in its price level.
- **Top of book:** `best_bid()`, `best_ask()` and `next_to_fill(side)`, returning `std::optional` when a side is empty.
- **Deterministic:** time is an input, and there are no clocks or randomness inside the engine. The same input
  always gives the same trades.
- **Robust:** order ids must strictly increase, so ids are never reused. Bad input throws. Internal invariants are
  `assert`ed. `cancel` is `noexcept`.

## Example

```cpp
#include "orderbook/order_book.hpp"
using namespace orderbook;

OrderBook book;
book.add(Order{1, Side::Sell, 10, 2, /*time=*/0});    // ask: 2 @ 10
book.add(Order{2, Side::Sell, 11, 2, /*time=*/1});    // ask: 2 @ 11

auto trades = book.add(Order{3, Side::Buy, 12, 5, /*time=*/2});
// trades: {buy 3, sell 1, 2 @ 10}, {buy 3, sell 2, 2 @ 11}
// the leftover 1 rests as a bid at 12: best_bid() == 12, best_ask() is empty

bool cancelled = book.cancel(3);                      // true; the book is now empty
```

## Design

| Part | Choice | Why |
|---|---|---|
| Price levels | `std::map<price, level>` (bids use `std::greater`) | sorted, so the best price is `begin()` |
| Orders in a level | `std::list<Order>` | FIFO, and iterators stay valid when other orders are erased |
| Id lookup | `std::unordered_map<id, list iterator>` | O(1) cancel without searching |
| Both sides | one generic matching loop using the map's `key_comp()` | the same code for bids and asks |

Every decision, with the alternatives considered and when each would win, is written up in
[docs/DESIGN.md](docs/DESIGN.md). This includes exception-safety guarantees, the id policy and the book invariants.
The node-based containers are a deliberate "correct first" choice. Milestone 3 replaces them only where
profiling shows a need.

## Build and test

Requires a C++20 compiler (g++ 13.3.0), CMake 3.24+ and optionally Ninja. GoogleTest is fetched automatically.

```bash
cmake -S . -B build -G Ninja
cmake --build build
ctest --test-dir build --output-on-failure
```

## Layout

```
include/orderbook/   order.hpp, order_book.hpp: the engine (header-only for now)
tests/               GoogleTest unit tests
docs/                DESIGN.md (decisions), ROADMAP.md (plan), PROGRESS.md (log)
bench/               benchmarks (milestone 3)
```

## Roadmap

1. **Core book:** add, cancel, match with price-time priority (done); modify (next)
2. **Market data replay:** parse NASDAQ TotalView-ITCH 5.0 and rebuild the book for real symbols
3. **Measure, then optimise:** p50/p99/p99.9 latency, cache-friendly structures, no allocation on the hot path
4. **Threading:** a lock-free SPSC ring buffer between the feed and engine threads, with core pinning
5. **Write-up:** an architecture diagram and a before/after latency table

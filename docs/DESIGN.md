# Design decisions

Why the engine is built the way it is. One entry per decision: what I chose, why, what else I could have
used, and when that alternative would be the better choice.

How to use this file:
- Entries marked `NOTES` are Claude's summary of our discussions, kept so I remember the options.
  **I rewrite each one in my own words** (as I'd say it in an interview), then mark it `DRAFT` for review.
- The **Interview answer** lines are mine to write. Claude does not fill them.
- Status: `TODO` (not discussed yet) → `NOTES` (summary of discussion) → `DRAFT` (my words) → `REVIEWED`.
- "When it would win" matters as much as "why not". Most alternatives are right *somewhere*.

## Entry template

```
### N. <decision>
Status: TODO
Code: <file:line or function>     Tests: <test names that rely on it>

**Problem.** What has to be true / what the code needs to do.
**Choice.** What I used.
**Why.** 2–4 reasons. Include complexity (Big-O) and failure modes where relevant.

| Alternative | Why not here | When it would win |
|---|---|---|
| ... | ... | ... |

**Revisit.** When this might change (milestone, measurement that would trigger it).
**Interview answer (1–2 sentences).**
```

## Book invariants (must be true after every public call)

1. Every resting `Order` has `price > 0` and `remaining_qty > 0` (the constructor checks both; `Order::fill` never takes remaining below 0, and matching removes an order the moment it reaches 0).
2. No price level in `bids_` / `asks_` is empty: whoever removes the last order at a price erases the level.
3. Every resting order has exactly one entry in `ids_`, and every entry in `ids_` points at a resting order.
4. Order ids are strictly increasing in arrival order, so an id is never reused, even after a cancel or a full fill (entry 22).
5. Within a level, list order = arrival order (time priority).
6. The book is never crossed: whenever both sides are non-empty, best bid < best ask. Matching guarantees it, because an order that would cross trades first.

Every function that changes the book must keep all of these. Every function that reads the book may rely on them.

---

## Part A: data types

### 1. Price representation
Status: NOTES
Code: `include/orderbook/order.hpp`     Tests: `OrderTest.*`

**Problem.** Prices are compared for equality, used as map keys, and summed. Two orders at "the same price" must land on the same level.
**Choice.** `std::int64_t` ticks (price ÷ tick size).
**Why.**
- Integer equality is exact. With `double`, `0.1 + 0.2 != 0.3`, so a computed price and a literal price become two different levels and never match.
- `NaN` breaks `std::map`'s ordering (`NaN < x` and `x < NaN` both false) → undefined behaviour.
- Integer arithmetic is fast and deterministic across machines.

| Alternative | Why not here | When it would win |
|---|---|---|
| `double` | inexact equality; `NaN`; rounding drift when summing | analytics, risk models, anything that needs fractions and tolerates error |
| `float` | same problems, worse precision (~7 digits) | GPU / ML workloads where memory matters more than exactness |
| decimal / fixed-point class | heavier, a type to build and test | accounting systems, many currencies with different decimal places |
| `std::int32_t` ticks | overflows at ~2.1 billion ticks | memory-tight hot paths (milestone 3) when the price range is known to fit |

**Trap.** `Order{1, Side::Buy, 100.7, 10, 0}` compiles and silently truncates to 100. Brace-init blocks narrowing only for constants; `-Wconversion` warns.
**Revisit.** Milestone 2: ITCH prices are 4-decimal fixed point in a `uint32`. Map them to ticks.
**Interview answer.**

### 2. Quantity: signed or unsigned
Status: NOTES
Code: `Order::original_qty_`, `remaining_qty_`     Tests: `NegativeQuantityThrows`

**Problem.** Matching subtracts fills from remaining quantity. A bug must be visible, not silent.
**Choice.** `std::int64_t` (signed).
**Why.**
- An unguarded `remaining - fill` with unsigned types wraps to ~4 billion: a huge phantom order, silently.
- With signed types the same bug gives a negative number that tests or `assert(qty >= 0)` catch, and UBSan flags signed overflow.
- `fill = min(incoming_remaining, resting_remaining)` makes underflow impossible *if every subtraction uses it*; signed is the safety net when one doesn't.
- C++ Core Guidelines ES.106: don't use unsigned just to avoid negative values.
- Side effect: `Order{..., -1, ...}` with an unsigned field would not compile (brace-init narrowing), so the negative-quantity test only makes sense with signed.

| Alternative | Why not here | When it would win |
|---|---|---|
| `std::uint32_t` / `std::uint64_t` | silent wrap-around; signed/unsigned comparison warnings | wire formats (ITCH uses `uint32` shares), bit manipulation |
| strong type `Qty` wrapper | more code now | refactor day: prevents swapping price and quantity arguments (both `int64_t`) |

**Interview answer.**

### 3. Side as `enum class`
Status: NOTES
Code: `enum class Side`     Tests: all `OrderBookTest.*`

**Problem.** Two values, must not mix with integers or other enums.
**Choice.** `enum class Side { Buy, Sell };`
**Why.**
- Scoped: must write `Side::Buy`, no name clashes.
- No implicit conversion to `int`, so `if (side == 1)` does not compile.
- It's a value, not a pointer, so it can't be null. No validation needed (except deliberate abuse like `static_cast<Side>(7)`).

| Alternative | Why not here | When it would win |
|---|---|---|
| plain `enum` | names leak into the surrounding scope; converts to `int` silently | C code / C APIs |
| `bool is_buy` | `f(true)` is unreadable at the call site; no room for a third value | almost never in an API; maybe a packed internal struct |
| `char` ('B'/'S', as in ITCH) | any char is accepted | parsing the wire format; convert to `Side` at the boundary |

**Revisit.** Milestone 3: `enum class Side : std::uint8_t` shrinks it from 4 bytes to 1.
**Interview answer.**

### 4. Time is an input, not a clock read
Status: NOTES
Code: `Order` constructor `time` parameter     Tests: all (fixed timestamps)

**Problem.** Design rule 4: the engine must be deterministic.
**Choice.** The caller passes the timestamp. The engine never reads a clock.
**Why.**
- Same inputs → same outputs, so tests are repeatable.
- Replaying an ITCH file (milestone 2) must use the file's timestamps, not the time of replay.
- Time priority actually comes from list position (arrival order), not from comparing timestamps.

| Alternative | Why not here | When it would win |
|---|---|---|
| read `std::chrono::steady_clock` inside the engine | non-deterministic tests and replays | outer layer only: the gateway stamps orders as they arrive |
| sequence number instead of a timestamp | loses real time for latency stats | as a tie-breaker, or when only order matters |
| `std::chrono::nanoseconds` instead of raw `int64_t` | slightly more typing | refactor day: the type system prevents mixing ms and ns |

**Interview answer.**

---

## Part B: the `Order` class

### 5. Validation in the constructor (class invariant)
Status: NOTES
Code: `Order::Order(...)`     Tests: `ZeroQuantityThrows`, `NegativeQuantityThrows`, `ZeroPriceThrows`, `NegativePriceThrows`

**Problem.** Invariant: price > 0 and quantity > 0 for every `Order` that exists.
**Choice.** Throw `std::invalid_argument` from the constructor.
**Why.**
- If the constructor throws, the object never exists. So *every* `Order` in the program is valid, and no function needs to re-check.
- With `is_valid()`, invalid objects exist and every caller must remember to check. Forget once and a 0-quantity order sits in the book; the bug appears far from its cause.
- Zero is invalid too: a 0-share order or a 0 price is meaningless.

| Alternative | Why not here | When it would win |
|---|---|---|
| `bool is_valid()` checked by callers | invalid objects can exist; relies on every caller | objects that are legitimately "not ready yet" (e.g. built field by field from a parser) |
| factory returning `std::optional<Order>` | loses *why* it failed | when failure is common and exceptions are banned |
| factory returning `std::expected<Order, Error>` (C++23) | needs C++23 | hot paths with exceptions disabled; carries the error reason |
| `assert` only | compiled out in release builds | for programmer errors, not for input validation |

**Also explain.** If a constructor throws, the destructor does **not** run (the object's lifetime never started). Members already constructed **are** destroyed. That's why resources should live in RAII members (`std::unique_ptr`, containers): a raw `new` in a throwing constructor leaks.
**Revisit.** Exceptions on the hot path (milestone 3): validate at the gateway, then construct without checks inside the engine?
**Interview answer.**

### 6. Private members with `const` getters
Status: NOTES
Code: `class Order`     Tests: `ValidOrderStoresFields`

**Problem.** After the constructor checks the values, nothing outside the class may break them.
**Choice.** Private data members (trailing `_`), public `const` getters, `public:` section first.
**Why.**
- Public fields would let `o.price_ = -5;` bypass all validation.
- Getters are `const` so they can be called through `const Order&`.
- Quantity *will* change (fills), so it gets a controlled operation (`fill(qty)`) that enforces the rule, not a setter.

| Alternative | Why not here | When it would win |
|---|---|---|
| public `struct` with plain fields | no invariant protection | plain data with no invariant (a `Trade` record, a parsed message) |
| `const` public data members | object can't be assigned; moves fall back to copies; friction with containers | rarely; small immutable value types that never go in containers |
| getters + setters for every field | setters reopen the hole the constructor closed | never for invariant-holding types |

**Naming.** Types `PascalCase`; functions `snake_case` with no `get_` prefix (`price()`, like `size()`); members `price_`; never a leading underscore + capital (`_Price` is reserved).
**Interview answer.**

### 7. Member initializer list
Status: NOTES
Code: `Order::Order(...)`     Tests: —

**Problem.** Initialise members correctly and once.
**Choice.** `: id_{id}, side_{side}, ...` then validate in the body.
**Why.**
- Members are initialised directly, not default-initialised then assigned.
- `const` members and references can *only* be set this way.
- Members are always initialised in **declaration order**, whatever order the list is written in. `-Wreorder` warns if they differ.
- Throwing from the body after initialisation is fine: the object still never comes into existence.
- Parameter names differ from members (`id` vs `id_`), so no shadowing and no `this->`. `-Wshadow` catches mistakes.

| Alternative | Why not here | When it would win |
|---|---|---|
| assign in the constructor body | double work; impossible for `const`/reference members | never preferred |
| default member initializers (`std::int64_t price_{0};`) | every `Order` gets its values from the constructor anyway | defaults shared by several constructors |

**Interview answer.**

---

## Part C: the `OrderBook`

### 8. Price levels: sorted map of price → level
Status: NOTES
Code: `bids_`, `asks_`     Tests: `BestBidHighestPrice`, `BestAskLowestPrice`, `CancelHigherPriceBid`, `CancelLowerPriceAsk`

**Problem.** Fast access to the best price; insert a new level; remove an empty level.
**Choice.** `std::map<std::int64_t, std::list<Order>>` (a sorted balanced tree).
**Why.**
- Best price = `begin()`: O(1). Insert or find a level: O(log L) for L levels. Erase a level by iterator: amortised O(1).
- It stays sorted automatically, so the best price is always at the front.
- Iterators to other levels stay valid when one level is inserted or erased.
- A *hash* map (`std::unordered_map`) has no order. It can't give you the best price without scanning.
- Invariant 2 (no empty level) keeps `best_bid()` honest: an empty level left in the map would report a price with no orders.

| Alternative | Why not here | When it would win |
|---|---|---|
| `std::unordered_map` | unordered: best price needs an O(L) scan | lookups by exact key with no ordering (the id map, entry 16) |
| sorted `std::vector` of levels | insert/erase in the middle is O(L) shifting | few levels, mostly near the top: cache-friendly (milestone 3) |
| array indexed by tick (price − min price) | needs a known, bounded price range; memory | milestone 3: O(1) everything, the fastest real-world design |
| `std::priority_queue` of prices | can't remove a level from the middle | only ever pop the top |

**Use `find()`, not `operator[]`, for lookups.** `operator[]` inserts an empty level when the key is missing, breaking invariant 2. Use `operator[]` only in `add`, where creating the level is intended.
**Revisit.** Milestone 3 (`std::map` nodes are scattered in memory → cache misses).
**Interview answer.**

### 9. Bid side ordering with `std::greater`
Status: NOTES
Code: `bids_`     Tests: `BestBidHighestPrice`, `NextFillBetterBid`

**Problem.** Best bid = highest price, best ask = lowest. Want `begin()` = best on both sides.
**Choice.** `std::map<std::int64_t, std::list<Order>, std::greater<std::int64_t>>` for bids; default `std::less` for asks.
**Why.**
- The comparator is the map's third template parameter. It compares **keys only**, so it takes the key type: `std::greater<std::int64_t>`.
- Same code (`begin()`) works for both sides.
- Consequence: `bids_` and `asks_` are **different types**. You can't write `cond ? bids_ : asks_` (the two branches of `?:` must have the same type). Use a generic lambda (`[](auto& levels) {...}`) and call it with either map.

| Alternative | Why not here | When it would win |
|---|---|---|
| default map for both, `rbegin()` for bids | every bid access must remember to use reverse iterators | fine too; a matter of taste |
| store bids as negative prices | confusing; easy to forget to negate | never |
| one map for both sides | mixes two independent sorted sequences | never for a book |

**Interview answer.**

### 10. Orders within a level: FIFO container
Status: NOTES
Code: `std::list<Order>` per level     Tests: `NextFillSamePriceIsEarliest`, `CancelSamePrice*`, `CancelMiddleKeepsTimePriority`

**Problem.** Time priority (first in, first out), O(1) removal from the middle for `cancel`, and **iterators to other orders must stay valid** after any insert or erase (the id map stores them).
**Choice.** `std::list<Order>` (doubly linked list).
**Why.**
- `push_back`: O(1). `erase(it)`: O(1) given an iterator.
- **Iterator stability:** erasing one node invalidates only that node's iterator. Every iterator stored in `ids_` for other orders stays valid.
- Arrival order *is* time priority. No sorting needed.

**Iterator invalidation on erase:**

| Container | `erase` in the middle | Other iterators after erase |
|---|---|---|
| `std::list` | O(1) | **valid** (only the erased one dies) |
| `std::vector` | O(n), shifts later elements left | later ones invalid (point at the wrong element); a reallocating `push_back` invalidates **all** |
| `std::deque` | O(n) | all invalid |

| Alternative | Why not here | When it would win |
|---|---|---|
| `std::vector` | erase is O(n) and invalidates stored iterators | no cancels; or with index-based handles + tombstones (milestone 3) |
| `std::deque` | same invalidation problem | queue that only pops the front |
| `std::queue` | can't access or remove the middle | pure FIFO with no cancel |
| `std::priority_queue` | can't remove the middle; reorders equal elements (breaks time priority) | scheduling by priority |
| intrusive linked list / pooled nodes | more code | milestone 3: no allocation per order, better cache use |

**Revisit.** Milestone 3: `std::list` allocates every node separately (scattered memory, a `new` per order).
**Interview answer.**

### 11. Ownership: who owns each `Order`
Status: NOTES
Code: `bids_`, `asks_`, `ids_`     Tests: `AddCanceledID`, `CancelIdTwice`

**Problem.** Exactly one place owns each order; the other structures only refer to it.
**Choice.** The level lists own the `Order` objects. `ids_` holds `std::list<Order>::iterator` (a non-owning handle).
**Why.**
- Containers own their elements: no `new`/`delete` anywhere.
- Matching walks a level and reads `Order`s directly, with no extra id → order lookup per step.
- `cancel` reaches the node in O(1) through the stored iterator.
- One iterator type works for both sides: both maps hold `std::list<Order>`.

| Alternative | Why not here | When it would win |
|---|---|---|
| id map owns `Order`s; levels hold ids | matching needs a hash lookup per order; cancel still needs a list iterator or an O(n) scan | when orders are looked up by id far more often than matched |
| raw `new`/`delete` pointers | manual memory management; leaks on exceptions | never in modern C++ |
| `std::unique_ptr<Order>` in the list | an extra allocation and indirection; the list already owns nodes | polymorphic orders (different order types) |
| `std::shared_ptr<Order>` | unclear ownership, refcount cost | genuinely shared lifetime (rare here) |

**Interview answer.**

### 12. Empty side: `std::optional` return
Status: NOTES
Code: `best_bid()`, `best_ask()`, `next_to_fill()`     Tests: `NoBestBidBestAsk`, `NextFillEmpty`

**Problem.** An empty side is normal, not an error. The caller must not mistake "no price" for a price.
**Choice.** `std::optional<std::int64_t>` (C++17). Return `std::nullopt` when empty.
**Why.**
- The type itself says "maybe no value". The caller has to deal with it.
- Calling `begin()` on an empty map and dereferencing it is undefined behaviour (it's `end()`). **ASan didn't catch it**: `std::map`'s `end()` node lives inside the map object, not on the heap. Tests on empty cases are what catch it.
- Tests can compare directly: `EXPECT_EQ(ob.best_bid(), 10)` is false if empty. No `.value()`, which throws `bad_optional_access`.
- A lambda returning both `std::nullopt` and an `optional` needs an explicit return type (`-> std::optional<...>`): `std::nullopt` has its own type, `std::nullopt_t`.

| Alternative | Why not here | When it would win |
|---|---|---|
| sentinel value (`0`, `-1`, `INT64_MIN`) | can be mistaken for a real price | hot paths where an `optional`'s extra byte matters, with a documented sentinel |
| throw an exception | an empty book is normal, not exceptional | never for this |
| `bool has_bid()` + separate getter | two calls; easy to skip the check | C++11 code without `optional` |
| output parameter + `bool` return | clumsy at the call site | C APIs |

**Interview answer.**

### 13. `next_to_fill` returns an id
Status: NOTES
Code: `next_to_fill(Side)`     Tests: `NextFillSamePriceIsEarliest`, `NextFillBetterBid`, `NextFillBetterAsk`

**Problem.** Callers need to see which order fills next (the *earliest* order at the best price), without being able to change the book.
**Choice.** `std::optional<std::uint64_t>`: the id of the front order of the best level.
**Why.**
- An id is a plain value. It can't dangle.
- It keeps the book's invariants private: callers can't fill or edit an order behind the book's back.
- It doesn't expose `std::list` in the public interface, so the container can change at milestone 3 without breaking callers.
- Matching (a member function) uses iterators *privately*.

| Alternative | Why not here | When it would win |
|---|---|---|
| `const Order*` | dangles after a full fill or cancel (`erase` frees the node) → use-after-free | short-lived views inside a single function |
| `const Order&` | also dangles; can't express "empty" | same |
| copy of `Order` (`std::optional<Order>`) | a snapshot that goes stale; ~48-byte copy | when the caller needs all the fields at once |
| mutable iterator | lets callers break invariants; leaks the container type | inside the class only |

**Interview answer.**

### 14. `add()` parameter: `const Order&` vs by value + `std::move`
Status: NOTES
Code: `OrderBook::add`     Tests: all `add` callers

**Problem.** The book keeps its own copy of the order. Copy only when the caller wants to keep theirs.
**Choice.** `add(Order o)` by value, then `push_back(std::move(o))`.
**Why.** See the reference notes below. In short: by value copies only when the caller passes an lvalue; it moves when the caller passes a temporary or `std::move(order)`. `const Order&` always copies (you can't move from `const`). `Order&&` rejects lvalue callers.
**`Order` today:** all integers, so move = copy. The choice is about the right habit for when `Order` gains a `std::string`.
**Use-after-move trap fixed in `add`:** read `o.id()` and `o.price()` into locals *before* `push_back(std::move(o))`, or read them from `level.back()` afterwards.

| Alternative | Why not here | When it would win |
|---|---|---|
| `const Order&`, then `push_back(o)` | always copies, even from temporaries | the function only *reads* the order and doesn't keep it |
| `Order&&` only | `ob.add(order)` with an lvalue doesn't compile | when you want to force callers to give up ownership |
| `emplace` with constructor arguments | `Order` validates in its constructor; building it inside the book hides where the throw comes from | heavy objects built in place, no copy or move at all |

**Interview answer.**

#### Reference notes: copy vs move (written by Claude, for study)

**1. Value categories.**
- *lvalue*: has a name or an address you can take (`o`, `v[0]`). Others may still use it, so it must not be stolen from.
- *rvalue*: a temporary with no name (`Order{...}`, a function's return value). Nobody can see it afterwards, so stealing is safe.
- **Rule:** if it has a name, it is an lvalue, *even if its type is `T&&`*. Inside `void add(Order&& o)`, the expression `o` is an lvalue, so `push_back(o)` copies.

**2. `std::move` does not move.** It is only a cast: `std::move(x)` is `static_cast<T&&>(x)`. It labels `x` as "safe to steal from". The actual move happens **only if a move constructor or move assignment operator is then chosen and runs**, inside whatever function receives it.

**3. So: is it actually moved? It depends on what receives it.**

| Receiver of `std::move(x)` | What runs | Is `x` moved from? |
|---|---|---|
| `f(T p)`, by value | `p` is built by T's **move constructor** | **yes** |
| `f(T&& r)` | binds a reference; nothing is constructed | **not yet**. Only if `f` itself does `std::move(r)` into something |
| `f(const T& r)` | binds a reference | **no**. You can't move from `const` |
| `T y = std::move(x);` | move constructor | **yes** |
| `y = std::move(x);` | move assignment | **yes** |
| `x` is `const T` | `std::move` gives `const T&&`, which only the copy constructor accepts | **no, silently copied** |
| `T` has no move constructor (e.g. it declares only a copy constructor) | falls back to the copy constructor | **no, copied** |
| `T` is trivially copyable (like `Order`: only integers) | "move" = copy the bytes | technically moved, but `x` is unchanged |

**Counting rule.** Count the *new objects* created:
- a **by-value** parameter creates one (its constructor runs)
- a **reference** parameter (`&`, `const&`, `&&`) creates none
- `push_back` creates one (the element)

Each new object is copy-constructed from an lvalue and move-constructed from an rvalue.

**4. What a move does.** For a type that owns a resource (`std::string`, `std::vector`, `std::unique_ptr`), the move constructor *takes the pointer* and leaves the source empty: O(1) instead of allocating and copying, O(n). For `Order` there is nothing to take, so move costs the same as copy.

**5. After `std::move(x)`,** assume `x` is "valid but unspecified":
- ✅ destroy it, assign a new value to it, call functions with no preconditions (`s.clear()`, `s.empty()`)
- ❌ read its value and rely on it; call functions with preconditions (`v.front()`)

`bids_[o.price()].push_back(std::move(o));` is **safe**: `o.price()` is evaluated before `push_back` starts (C++17 sequences the object expression before the arguments), and the move happens inside `push_back`. Reading `o` on the *next* line would not be safe.

**6. Counting operations for `add`** (one copy/move = one construction of an `Order`):

| Signature | `ob.add(order)` (caller keeps it) | `ob.add(std::move(order))` / `ob.add(Order{...})` (caller gives it away) |
|---|---|---|
| `add(const Order& o)` + `push_back(o)` | 1 copy | 1 copy (can't move from `const&`) |
| `add(Order o)` + `push_back(std::move(o))` | 1 copy + 1 move | 1–2 moves, 0 copies |
| `add(Order&& o)` + `push_back(std::move(o))` | does not compile | 1 move |
| `add(Order&& o)` + `push_back(o)` | does not compile | **1 copy** (the bug we found) |

By value is the usual choice for **sink parameters** (functions that keep their own copy): one signature that copies only when the caller wants to keep theirs.

**7. Experiment, with my predictions and the actual output:**
```cpp
#include <cstdio>
#include <vector>
struct Probe {
  Probe() = default;
  Probe(const Probe&) { std::puts("copy"); }
  Probe(Probe&&) noexcept { std::puts("move"); }
};
void by_value(Probe p)       { std::vector<Probe> v; v.reserve(1); v.push_back(std::move(p)); }
void by_rref(Probe&& p)      { std::vector<Probe> v; v.reserve(1); v.push_back(p); }
void by_cref(const Probe& p) { std::vector<Probe> v; v.reserve(1); v.push_back(p); }
int main() {
  Probe a;
  by_value(a);             // predicted: move               actual: copy, move
  by_value(std::move(a));  // predicted: copy, move         actual: move, move
  by_rref(Probe{});        // predicted: nothing            actual: copy  (p has a name → lvalue)
  by_cref(std::move(a));   // predicted: doesn't compile    actual: copy  (const& binds anything)
  const Probe c;
  Probe d = std::move(c);  //                               actual: copy  (can't move from const)
}
```

**Read:** Tour ch. 4.6 (copy and move); cppreference "std::move", "Move constructors", "Value categories".

### 15. Crossing orders before matching exists (temporary)
Status: SUPERSEDED by entry 17 (matching landed in `9093e60`; both tests below were removed)
Code: `OrderBook::add`     Tests: (removed) `CrossingOrderRestsUntilMatching`, `DISABLED_FillOrder`

**Problem.** A buy at or above the best ask (or a sell at or below the best bid) should trade. Matching isn't built yet.
**Choice.** Rest the order for now. The matching expectation is written as a `DISABLED_` test.
**Why.** It keeps `add` simple and testable today, and the disabled test is a reminder that shows up in every ctest run.
**Crossing condition:** buy price ≥ best ask, or sell price ≤ best bid. (Buy 10 vs sell 11 does *not* cross.)

| Alternative | Why not here | When it would win |
|---|---|---|
| reject crossing orders | callers would need changing when matching lands | a "post-only" order type (real exchanges have these) |

**Revisit.** Done: matching replaced this. Kept as a record of the tests-first step: a disabled test as a visible reminder.

### 16. Cancel by id: hash map id → location
Status: NOTES
Code: `ids_`, `OrderBook::cancel`, `OrderBook::remove_order`     Tests: `Cancel*`, `CancelFullFillRestingOrder`, `CancelPartiallyFillRestingOrder`

**Problem.** Find any order by id and remove it, both in O(1), without breaking the other invariants.
**Choice.** `std::unordered_map<std::uint64_t, std::list<Order>::iterator> ids_`.
**Why.**
- Hash lookup by exact key: O(1) on average. No ordering needed, so a hash map beats `std::map` here (the opposite of entry 8).
- The iterator alone is enough: the `Order` it points at knows its own side and price. Storing side and price too would duplicate data that must be kept in sync.
- `cancel` steps:
  1. `find` the id (one lookup; avoid `count` then `[]`, and never `[]` for lookups because it inserts on a miss)
  2. read side and price through the iterator **before** erasing (after `erase` it dangles)
  3. `find` the level and `erase` the node
  4. erase the level if it's now empty (invariant 2)
  5. erase the id entry by iterator
- Unknown id → `return false`, not throw. On a real exchange this is routine: the order may have filled just before the cancel arrived. `[[nodiscard]]` stops callers ignoring the result.
- Duplicate id on `add` → throw `std::invalid_argument`. Ignoring it would leave an order that can never be cancelled (the id map would point at a different order). Check **before** changing anything. (Now part of the wider id rule, entry 22.)
- Steps 2–5 live in one private helper, `remove_order(IdMap::iterator)`, shared by `cancel` and matching. It takes the `ids_` iterator, so `cancel` does one hash lookup, and erasing by iterator has no `end()` trap. It's `noexcept`.

| Alternative | Why not here | When it would win |
|---|---|---|
| `std::map<id, ...>` | O(log n) and you don't need ids sorted | if you need ids in order (e.g. "list all orders") |
| linear search of every level | O(n) | tiny books |
| store side + price, then search the level for the id | O(level size) to find the node | if you can't store iterators (e.g. vector-based levels) |
| also store the map iterator to the level | more state to keep in sync | milestone 3: saves the O(log L) level lookup. It's safe because a level is erased only when its last order is gone, and by then no id entry refers to it. |

**Erase edge cases.** Last order in a level; the best level; the only order on a side; middle of a level; unknown id; cancel twice; reuse an id after cancel. All tested.
**Exception safety of `add` (see entry 21).** Fixed in `450dce5`: the id slot is reserved first with `try_emplace` and rolled back if the level push throws.
**Interview answer.**

### 17. Matching: price-time priority, partial fills, sweeps
Status: REVIEWED
Code: `OrderBook::add`, `OrderBook::match`, `Order::fill`     Tests: `EqualPriceMatch`, `NonCrossOrder`, `Fill*`, `FullFill*`, `StopLimit*`, `TimePriority*`, `PartiallyFill*`, `Cancel*Fill*`, `AddFilledID`, `OrderTest.*Fill*`

**Problem.**
An incoming order must trade against the opposite side before it rests: best price first, and within a price, the earliest order first (price-time priority). It may fill several resting orders across several price levels (a sweep).

**Choice.**
`add` matches the incoming order immediately, then rests any leftover.
1. **Validate first** (entry 22): reject an id ≤ the last accepted id. Nothing has changed yet. Then set `last_id_ = id` straight away, before anything can change.
2. **Match loop.** Check for empty *before* reading `begin()`; `&&` short-circuits, so the price is never read on an empty map.
   - incoming buy: `while (asks_ not empty && best ask <= incoming price)`
   - incoming sell: `while (bids_ not empty && best bid >= incoming price)`
   - implemented once for both sides as `while (!levels.empty() && !levels.key_comp()(incoming price, levels.begin()->first))`; see "One loop for both sides" below.
3. **Each trade** is against the next-to-fill order (the front of the best level):
   - quantity = `min(incoming remaining, resting remaining)`
   - price = the **resting** order's price
   - both orders' remaining quantity drops by that amount, via a new `Order::fill(qty)`
4. **Resting order fully filled:** remove it through the shared remove helper (list, then `ids_`, then the level if empty), the same path `cancel` uses.
5. **After the loop:**
   - incoming fully filled → it never enters the book (nothing to erase).
   - otherwise → the leftover rests at **its own** price, with its own arrival time, and is added to `ids_`.
6. **Return** a `std::vector<Trade>`. `Trade` = buy id, sell id, price, quantity, time (the incoming order's time; the engine has no clock).

**`Order::fill(qty)`:** `fill` is public, so a bad `qty` is bad input and it **throws** `std::invalid_argument` (entry 21, row 1). Bad means `qty > remaining` (it would break the invariant 0 ≤ remaining ≤ original) or `qty <= 0`. Both are tested (`OrderTest.OverfillThrows`, `ZeroFillThrows`, `NegativeFillThrows`), and so is "a throwing fill leaves the order unchanged". Matching always passes `min(...)`, so inside the engine this never fires.

**Worked example (first test).** Asks: 2 @ 10, 2 @ 11. A buy for 5 @ 12 arrives.
- trade 2 @ 10 → the ask at 10 is fully filled, so level 10 is erased
- trade 2 @ 11 → the ask at 11 is fully filled, so level 11 is erased
- `asks_` is empty, so the loop stops; the leftover 1 rests as a bid @ 12
- result: 2 trades, `best_ask()` empty, `best_bid()` = 12

**Why.**
Match before resting the order, to keep invariant 6: if orders weren't matched as soon as they arrive, the book would show impossible best prices. Inside the match function, check that the levels aren't empty before reading them, and use `key_comp` to check for a crossing price: if the best price doesn't sort after the incoming price, a trade can happen. Each trade reduces both remaining quantities by the minimum of the incoming and the best order. The trade price is the resting order's price, because it was there first and showed that price. Every order has a unique id, and ids are never reused, so any `Trade` can be traced back to its orders.

| Alternative | Why not here | When it would win |
|---|---|---|
| pro-rata matching | each trade must update every order at the level (O(level size) instead of O(1) at the front), and needs a rounding rule for leftover lots; above all, NASDAQ (the milestone 2 data) uses price-time, so the engine must follow the same rule | markets that want to reward size instead of speed, such as some interest-rate futures and some options markets. Side effect: traders post bigger orders than they really want, to win a larger share of each fill |
| match in a separate pass after `add` | orders would sit in the book unmatched, so it would show impossible (crossed) best prices between passes | auctions (the open and close): collect orders without matching, then run one matching pass at a single price |

**One loop for both sides (implementation choice).** The two maps have different types and opposite orderings. Options:

| Option | Trade-off |
|---|---|
| `if`/`switch` on side with two copies of the loop | clearest at first, but every fix must be made twice |
| one generic loop + a per-side `crosses(best)` lambda | explicit and easy to explain; one extra lambda per call site |
| **one generic loop + `levels.key_comp()`** (chosen) | the map's own comparator answers "is the incoming price ahead of the best?", so stop when `comp(incoming, best)` is true. No extra code, and it can't disagree with how the map is sorted. Be ready to explain the table below. |

| Map | Comparator | Incoming | Best | `comp(incoming, best)` | Stop? |
|---|---|---|---|---|---|
| asks | `less` | buy @ 12 | 10 | false | no, trade |
| asks | `less` | buy @ 9 | 10 | true | yes |
| bids | `greater` | sell @ 9 | 10 | false | no, trade |
| bids | `greater` | sell @ 11 | 10 | true | yes |

`best = levels.begin()->first` works for both maps because each is sorted best-first. The only side-specific steps are which map to pass (the opposite side) and the `buy_id`/`sell_id` order in the `Trade`.

**Edge cases (all tested).** Partial fill of incoming / of resting; exact fill; multi-level sweep that stops on price (`StopLimit*`) and one that empties the side; equal price trades, one tick apart doesn't; same-price time priority; cancel after a full fill (`false`) and after a partial fill; reuse of a fully filled id.
**Rules carried over from cancel (how they were applied):**
1. A fully filled order must leave `ids_` too (invariant 3). Matching calls the same private `remove_order` as `cancel`.
2. `remove_order` may erase the whole best level, so the loop never holds a level iterator across iterations. It re-reads `levels.begin()` in the loop condition, and reads the resting order's id *before* removing it.
3. Erase a level when its last order fills (invariant 2). Handled inside `remove_order`.

**Revisit.**
- Milestone 3: `std::map` + `std::list` were chosen for correctness (rule 2). Measure before replacing them.
- Trade reporting: returning a vector loses trades if `emplace_back` throws mid-match (entry 21). A callback or output queue would publish each trade as it happens.
- Order types: market orders, IOC (cancel the leftover instead of resting it) and post-only (reject if it would cross) all reuse this loop with a different "after the loop" step.

**Interview answer.**
Matching follows price-time priority: an incoming order is matched against the best price on the opposite side, and at that price, the oldest order first. The incoming order is matched before it rests, so the book is never crossed; a crossed book would show impossible best prices. Matching stops when the opposite side is empty or its best price no longer crosses the incoming price. Each trade's size is the minimum of the two remaining quantities, so no order is overfilled. The price is the resting order's price, because it was there first and showed that price. A filled resting order leaves the book through `remove_order`, the same path as `cancel`, and a fully filled incoming order never rests. One thing I'd improve: `add` returns the trades in a vector, so if it fails mid-match, trades that already happened could be lost; I'd publish each trade as it happens through a callback instead.

---

## Part D: build and tooling

### 18. CMake: library target + `INTERFACE` options target
Status: NOTES
Code: `CMakeLists.txt`

**Problem.** Same warnings and sanitizer flags on every target, in one place, without forcing them on code that links the library.
**Choice.** `add_library(orderbook_options INTERFACE)` holding compile and link options; each target links it `PRIVATE`.
**Why.**
- An `INTERFACE` library compiles nothing; it's a bundle of usage requirements, applied to whoever links it. You must **link** it (`target_link_libraries`), not pass its name as a flag.
- `PRIVATE`: this target uses it, its users don't get it. `PUBLIC`: both. `INTERFACE`: only users. Ask "do users of this target need it to compile against it?" Include dirs → `PUBLIC`; warning flags → `PRIVATE`.
- `CMAKE_CXX_EXTENSIONS OFF` gives `-std=c++20`, not `gnu++20`. Only standard C++ compiles.
- Roles: CMake *generates* `build.ninja` (configure step); Ninja *runs* the compile commands and rebuilds only what changed.

| Alternative | Why not here | When it would win |
|---|---|---|
| global `add_compile_options()` / `CMAKE_CXX_FLAGS` | applies to everything, including third-party code (GoogleTest) | tiny single-target projects |
| repeat flags on every target | copies drift apart | never |

**Interview answer.**

### 19. Sanitizers (ASan + UBSan) on in tests
Status: NOTES
Code: `orderbook_options`

**Problem.** Memory errors and UB (use-after-free, dangling iterators, signed overflow) often don't crash. Tests alone may pass.
**Choice.** `-fsanitize=address,undefined` at compile **and** link time.
**Why.**
- Compile time: instruments every memory access. Link time: adds the runtime those checks call.
- **Limits:** they only catch what actually executes, and not everything (dereferencing `std::map::end()` wasn't caught, because it's not heap memory).

| Alternative | Why not here | When it would win |
|---|---|---|
| no sanitizers | silent memory bugs | benchmark builds |
| Valgrind | ~20–50× slower; no recompile needed | checking a binary you can't rebuild |
| ThreadSanitizer | can't combine with ASan; no threads yet | milestone 4 (threading), as a separate build |

**Revisit.** Milestone 3: benchmarks need a build without sanitizers (they slow code 2–3×). Add a CMake option.

### 20. GoogleTest via `FetchContent`
Status: NOTES
Code: `CMakeLists.txt`

| Alternative | Why not here | When it would win |
|---|---|---|
| system package (`apt install libgtest-dev`) | version depends on the machine; others must install it | locked-down build machines |
| git submodule | extra git steps for every clone | offline builds |
| package manager (vcpkg / Conan) | another tool to learn and set up | many dependencies |
| Catch2 / doctest | GoogleTest is the most common in industry | header-only simplicity, faster compiles |

**Note.** Pin a release tag (e.g. `v1.15.2`) rather than a commit hash for readability.

### 21. Exception safety and invariant checks
Status: REVIEWED
Code: `OrderBook::add`, `OrderBook::cancel`, `OrderBook::remove_order`

**Three kinds of failure, three responses:**

| Kind | Example | Response |
|---|---|---|
| bad input from outside | id ≤ last accepted id (entry 22), price ≤ 0, `fill` overfill, unknown id | detect and report: throw, or return `false` |
| a bug inside the engine (broken invariant) | level missing in `cancel`; stale iterator in `ids_` | **don't "handle"**: the state is already corrupt. Prevent by design, catch early with `assert` and tests |
| resource failure | `std::bad_alloc` when a container grows | exception-safety guarantees |

**Exception-safety guarantees:**
- **nothrow:** never throws (`list::erase`, `map::erase(it)`, `unordered_map::erase(it)`). `cancel` can be `noexcept`.
- **strong:** if it throws, nothing changed. `add` gives this **only** for rejected input (a bad id throws before anything changes), and the resting step on its own still rolls back.
- **basic:** if it throws, invariants still hold, but the state may have changed. Now that `add` matches, this is what `add` gives overall: trades may already have happened when resting the leftover throws. Normal for a matching engine.

**Revisit.** If `trades.emplace_back` throws `bad_alloc` mid-match, the fills have happened but the caller never receives the `Trade`s. Real engines publish each trade as it happens (a callback or an output queue) instead of returning a vector at the end. Out of scope for milestone 1.

**Interview answer.**
There are 3 kinds of failure that can occur in the code. First is bad input from outside: an id that is not greater than the last one, or a non-positive price, throws; an unknown id in `cancel` returns false. Rejected input throws before anything changes (strong guarantee). Second is a broken invariant, such as a missing level in the bids or asks, or a stale iterator in `ids_`. I assert on a missing level instead of handling it, because if it occurs, the order book is already corrupted, and continuing would cause more problems, which is worse than stopping. I prevent it by erasing a level as soon as it's empty and erasing an order's `ids_` entry whenever the order is erased. The assert is compiled out under `NDEBUG`, so it's a debug-time safety net; in a release build I rely on prevention and testing. Last is resource failure, where `add` gives the basic guarantee: once matching has happened, a failure while resting the leftover leaves the trades in place, but the rollback keeps the invariants. `last_id_` is set before matching, so a half-finished add can't leave a reusable id. Steps that can throw run first; nothrow steps run last. Finally, `cancel` can't throw, so it is marked `noexcept`.

### 22. Order ids: caller-supplied, strictly increasing
Status: NOTES
Code: `OrderBook::add`, `last_id_`     Tests: `AddDuplicateId`, `AddCanceledID`, `AddUsedID`, `AddZeroID`, `AddFilledID`

**Problem.** Every order needs an id that `cancel` and `Trade` can refer to. Should an id be reusable once its order has left the book (cancelled or fully filled)? An order that fully fills on arrival never enters `ids_`, so `ids_` alone can't answer that.

**Choice.** The caller supplies the id. `add` rejects any id ≤ the last accepted id (`std::invalid_argument`). The book stores one `std::uint64_t last_id_`, starting at 0, so id 0 is always rejected.

**Why.**
- O(1) time and O(1) memory: one integer, no matter how many orders arrive during the day.
- It also rejects reuse after a cancel or a full fill, which `ids_` can't detect.
- It keeps the `add(Order)` API, so existing tests barely change.
- ITCH replay (milestone 2) refers to orders by the exchange's own order reference number, so caller-supplied ids plug straight in.
- It's deterministic: the same input sequence gives the same ids.

| Alternative | Why not here | When it would win |
|---|---|---|
| (a) engine assigns ids (`add` returns the new id) | ITCH replay would need an extra map from ITCH ids to engine ids; every test changes | the engine *is* the exchange and ids come from nowhere else (a real venue's matching engine) |
| `unordered_set` of every id ever used | memory grows all day; one more hash lookup per add | ids are unique but **not** ordered (for example, several gateways each with their own id range) |
| check `ids_` only (the old behaviour) | allows reuse after a cancel or fill, so a late cancel from a client could hit a *new* order with the same id | ids are guaranteed unique upstream and reuse is impossible |

**Consequences (all done in `edce7f5` and `9093e60`):**
- **Code:**
  - Add `std::uint64_t last_id_ = 0;`.
  - In `add`, the first check becomes `if (o.id() <= last_id_) throw ...`.
  - The `try_emplace` "not inserted" branch can't happen any more: an increasing id is never already in `ids_`. That makes it a **bug**, not bad input, so turn it into an `assert` (entry 21, row 2).
  - Set `last_id_ = id` before matching to ensure that it captures the incoming order id even matching throws, which ensure basic guarantee.
  - Update `last_id_` even when the incoming order fully fills and never rests.
- **Tests:**
  - `AddDuplicateId` still throws (same id) ✅.
  - `AddCanceledID`: flip it to `EXPECT_THROW`, and keep the "book unchanged" checks.
  - New tests: lower id after higher → throws; id 0 → throws; a fully filled id can't be reused.
  - Dropped: "a throwing `add` doesn't consume the id". With matching, an accepted id is used up even if `add` fails later (see the `last_id_` bullet above).
  - All other tests already use increasing ids.
- **Entry 21:** the bad-input example changes from "duplicate id" to "id ≤ last accepted id" (done).

**Revisit.**
- When writing the ITCH parser, check the spec. If order reference numbers are only *unique* per day and not increasing, switch to the `unordered_set` alternative.
- ITCH "order replace" messages assign a new reference number to an existing order.

**Interview answer.**

### 23. Modify an order
Status: REVIEWED
Code: `OrderBook::reduce`, `OrderBook::replace`, `OrderBook::remaining_qty`     Tests: `ReduceTest.*`, `ReplaceTest.*`

**Problem.** A trader wants to change a resting order without managing a cancel and a new add themselves.

**Questions to decide (each answer becomes a test):**
1. **What can change?** Quantity, price, or both? Can the side change?
Quantity and price can change, the side is not reasonable to be changed.
2. **Time priority.** Which changes keep the order's place in the queue, and which send it to the back? Think about fairness: if raising the quantity kept priority, what could a trader exploit?
Reduce will keep the order, while other changes will send it to the back. Otherwise, every trader can change their quantity so that they have less risk or increase the volume so other traders can't match.
3. **Quantity meaning.** Is the new quantity the new *remaining* quantity or the new *original* quantity? What if the order is partly filled and the new quantity is ≤ what has already filled?
The new quantity is the new remaining quantity.
4. **Price change that crosses.** If the new price crosses the opposite side, does it trade immediately? Then what should `modify` return?
Trade immediately, and modify return vector of trades.
5. **Ids.** Does the modified order keep its id? Your id rule (entry 22) rejects ids ≤ `last_id_`, so "cancel + `add` with the same id" would throw. Options: an internal path that skips the check, or the modified order gets a **new** id. Hint: look at what ITCH does. Its "Order Cancel" message reduces shares in place, and its "Order Replace" message gives the order a new reference number.
Modified order gets new id.
6. **Time input.** When the order loses priority, whose time does it get? (Rule 4: time is passed in.)
The time that the caller for modify.
7. **Failure cases.** Unknown id, a new quantity ≤ 0, no actual change. Throw or return `false`? (Entry 21.)
Throw for unknown id and new quantity <= 0, most changes are throw by other functions, so ensure to try catch then rethrow.
8. **Exception safety.** If the price-change path is "remove, then re-add", what happens if the re-add throws?
Check the new order before removing the old one. If it throws because of bad_alloc the gurantee is basic.

**Choice.** Two operations instead of one `modify`, matching ITCH's two messages:
- **`reduce(id, qty)`**: lowers the quantity **in place**. The order keeps its id, price and place in the queue. It can only lower the quantity; anything else is a `replace`.
- **`replace(old_id, new Order)`**: for every other change (price, a larger quantity, or both). The new order must be on the **same side** as the old one; changing side throws `std::invalid_argument`, because a buy turned into a sell is a different order, not a modification (`ReplaceOrderWrongSide`). The new order has a **new id** (it must pass the `last_id_` rule) and the time the caller passes in, so it goes to the **back of the queue**. Its quantity is the new **remaining** quantity. If its price crosses, it **matches immediately**, so `replace` returns the `std::vector<Trade>` from `add`.
- **Order of steps in `replace`:**
  1. validate everything first: the old id exists, the new order is on the same side, the new `Order` is valid (its constructor throws), and the new id > `last_id_`
  2. `add` the new order (may trade)
  3. remove the old order with `remove_order` (`noexcept`, so it can't fail after step 2). **Look the old id up again first:** `add` inserts into `ids_`, and if that insert makes the `unordered_map` rehash, *every* `ids_` iterator from step 1 is invalidated (references stay valid; `std::map` and `std::list` iterators are never invalidated by an insert). Matching inside `add` can't remove the old order: it only touches the opposite side.
- **Failures:** bad input throws and changes nothing (strong guarantee). `bad_alloc` while adding the new order gives the **basic** guarantee, the same as `add` (entry 21), and the old order is still resting because it's only removed in step 3.

**Decided:**
- **Unknown id → no-op, consistent with `cancel`.** `replace` returns `std::optional<std::vector<Trade>>`: `std::nullopt` for an unknown id, otherwise the trades (possibly empty). `reduce` returns `[[nodiscard]] bool` (`false` for an unknown id).
- **`reduce(id, new_qty)` takes the new remaining quantity**, which is easier to validate:
  - `new_qty < 0` → throw `std::invalid_argument`
  - `new_qty >= remaining` → throw (that's not a reduction; use `replace`). Equal counts too: `reduce` reports "found" with `true` and "unknown id" with `false`, so a no-op would need a third answer. Throwing keeps `false` meaning exactly one thing.
  - `new_qty == 0` → remove the order, exactly like `cancel`
  - otherwise → lower the remaining quantity in place; it keeps its place in the queue
- **Consequence for milestone 2:** ITCH sends the shares *removed*, so the replay handler must compute `remaining - removed`. It therefore needs to read an order's remaining quantity by id. Add a query for that, for example `std::optional<std::int64_t> remaining_qty(id) const`. It also lets tests check quantities directly, which closes the gap found in the matching tests.

**Why.**
- Reducing keeps priority because it doesn't hurt anyone queued behind: they get filled sooner, not later. Increasing the quantity or changing the price would let a trader keep a queue position they didn't earn, so those changes go to the back.
- A replacement that crosses must trade at once to keep invariant 6 (the book is never crossed). Going through `add` reuses that logic instead of copying it.
- Validating before removing means bad input can't make a trader's order disappear.
- A new id on `replace` keeps the `last_id_` rule (entry 22) with no special case. Traceability comes from the trades (each records the ids at the time) and from an input log: the replace call itself links the old id to the new one, and replaying the log reproduces everything (rule 4). The book doesn't store old ids.

| Alternative | Why not here | When it would win |
|---|---|---|
| `modify` = cancel + add (always loses priority) | punishes a reduce, which doesn't hurt others; also leaves a gap between the two calls where the order is in neither state | very simple venues, or when every change really does affect others |
| in-place change for everything (always keeps priority) | lets traders raise size or move price while keeping a queue position they didn't earn | markets without time priority (pro-rata, entry 17), where there's no queue position to protect |
| **separate `reduce` and `replace` (chosen)** | | the replay in milestone 2 maps ITCH's "Order Cancel" to `reduce` and "Order Replace" to `replace`, one call per message |
| store old ids in the book for traceability | memory grows all day and matching never reads it (entry 22) | never inside the book; keep an input log or audit store outside it |

**Interview answer.**
I split modification into two functions, `reduce` and `replace`. They map one-to-one onto ITCH's Order Cancel and Order Replace messages. A reduction doesn't hurt the other orders in the queue, so `reduce` happens in place and keeps the order's priority, while a replaced order goes to the back of the queue, for fairness. `reduce` lowers the order's remaining quantity in place. It returns false for an unknown id, and throws if the new quantity is negative or not smaller than the remaining quantity, because that should be a `replace` call. If the new quantity is 0, the order is removed from the book, so all the book's invariants are preserved. `reduce` gives the strong guarantee. `replace` can change both the quantity and the price, but the order goes to the back of the queue. It returns `nullopt` for an unknown id and throws if the new order is on the wrong side; any other invalid input in the new order throws inside `add`. The old order is erased from the book only after the new order has been added successfully, and `replace` returns the resulting trades. `replace` gives the basic guarantee, because `add` only gives the basic guarantee. Finally, I have to look up the old order's iterator again after `add`, because inserting into `ids_` may cause a rehash, which invalidates the old iterators.

### 24. Time never goes backwards
Status: REVIEWED
Code: `OrderBook::add` (and so `replace`, which calls `add`), `last_time_`     Tests: `AddTimeBackward`, `ReplaceOrderInvalidTime`; `NextFillSamePriceIsEarliest` times fixed

**Problem.** Time is an input (rule 4), so nothing stops a caller passing a time earlier than one already seen. Trades would then carry times out of order, which makes tracing and audit confusing.

**Choice.** The book keeps `std::int64_t last_time_`. `add` throws `std::invalid_argument` if `o.time() < last_time_`, and sets `last_time_` once the order is accepted (the same timing as `last_id_`). **Equal times are allowed** (`>=`, not `>`): many events can share one timestamp, even at nanosecond resolution.

**Why.**
- Queue priority doesn't depend on this: it comes from list order (arrival order). The rule protects the **meaning of the timestamps**: trade times never go backwards, and a backwards time reveals an upstream bug (an out-of-order feed) immediately instead of letting it through silently.
- It costs one integer comparison, the same as the `last_id_` check. **No lock is needed:** the engine is single-threaded by design (milestone 4 feeds it through an SPSC queue from one producer), so `last_time_` is only ever touched by the engine thread.
- It belongs in `add`, not in `replace`, so there's one rule in one place. `replace` inherits it.

| Alternative | Why not here | When it would win |
|---|---|---|
| no check (trust the caller) | an out-of-order input goes unnoticed and trade times become misleading | inputs already come from a sequencer that guarantees order, and you've measured that the check matters (it won't) |
| check only in `replace` | two rules for the same data; `add` could still go backwards | never |
| clamp a backwards time to `last_time_` | silently rewrites input: hides the bug instead of reporting it (entry 21) | display-only systems where order matters more than exactness |
| a sequence number instead of time | an extra input field | when several sources are merged; real venues stamp a sequence number at the gateway |

**Revisit.** Milestone 2: check that ITCH timestamps never decrease within the file (count violations, as with ids in entry 22).

**Interview answer.**
Time should never go backwards. Queue priority comes from arrival order, not from the time field, so the rule protects what the timestamps mean, not matching. Backwards times would give trades and orders false timestamps, which makes them impossible to trace. Many orders can arrive at the same time, so equal times are accepted. The check is in `add`, and `replace` inherits it. A violation throws, because clamping the time would hide the upstream bug, while throwing reports it. The check is a single comparison with no lock, because the engine runs on a single thread, so it costs almost nothing, even once I add concurrency around the engine later.


---

## Part E: market data replay (milestone 2)

### 25. ITCH 5.0 replay: parse the feed, rebuild the book
Status: TODO (answer the questions before writing tests)
Code:     Tests:

**Problem.** Read one day of NASDAQ TotalView-ITCH 5.0 data and rebuild the order book for a few symbols, using the engine from milestone 1. The output must be checkable: we need evidence the rebuilt book is right, not just that the program finished.

**Background (NOTES).** *Checked on 16 Dec 2026 by decoding the first 3M messages of the `01302019` sample day.* The framing, the header layout and these message lengths all match: `A` 36, `F` 40, `E` 31, `X` 23, `D` 19, `U` 35, `R` 39 bytes. Each message type always had the same length. The first `A` decodes to ref 9005, `S`, 600 shares, `ARGX`, price 1072600 ($107.26), at 04:00:00.0006. `C` first appears at message 6,652,956 (08:43). It's 36 bytes, with printable `N` and price 710500 ($71.05), so its layout matches too.
- **Binary, big-endian** ("network byte order") integers. No text and no delimiters.
- **Framing in the sample files:** each message is preceded by a **2-byte big-endian length**. The first byte of each message is its **type** (a letter).
- **Common header:** type (1 byte), stock locate (2), tracking number (2), timestamp (**6 bytes**, nanoseconds since midnight).
- **Prices** are 4-byte integers with **4 implied decimals** ($12.34 = 123400). That's integer ticks already (rule 1).
- **Order reference numbers** are 8 bytes, unique within the day. **Stock** is 8 ASCII characters, padded with spaces on the right.
- **Messages that change the book:**

| Type | Name | Main fields (after the header) | Book call |
|---|---|---|---|
| `A` | Add Order | ref, side `B`/`S`, shares, stock, price | `add` |
| `F` | Add Order with MPID | same as `A`, plus a 4-char attribution | `add` |
| `E` | Order Executed | ref, executed shares, match number | `reduce` (remaining − executed) |
| `C` | Order Executed With Price | as `E`, plus printable flag and execution price | `reduce` (as `E`) |
| `X` | Order Cancel (partial) | ref, cancelled shares | `reduce` (remaining − cancelled) |
| `D` | Order Delete | ref | `cancel` |
| `U` | Order Replace | original ref, new ref, shares, price | `replace` |
| `R` | Stock Directory | stock, plus many listing fields | map stock locate → symbol |

- Everything else (system events, trading actions, trade messages for hidden orders, imbalance messages, …) doesn't change the displayed book and can be **skipped using its length**.

**Questions to decide (each answer becomes a test or a check):**
1. **Scope.** Which message types will you handle on day 1? Which do you skip, and how do you make sure a skipped message can't misalign the stream?
Handle `A`, `F`, `E`, `C`, `X`, `D`, `U` and `R`, and skip everything else. Every message starts with a 2-byte length, so to skip a message I read the length and jump over that many bytes. The next read then starts exactly at the next message's length, so a skipped type can never misalign the stream.
2. **Structure.** How do you separate *parsing bytes* from *applying messages to books*? Options: the parser returns message structs (a `std::variant` of message types, then `std::visit`, both C++17), the parser calls a handler interface (virtual functions), or one big `switch` that parses and applies in one place. Which one lets you test the parser **without a book** and the book **without a file**?
The parser returns a `std::variant` of message structs, with one struct per message type that I handle, each holding that message's fields. A separate step then applies the message to the right book. This split makes both halves testable alone: a parser test compares the returned variant with the expected struct, with no book involved, and an apply test builds a message struct by hand and feeds it to a book, with no bytes or file involved.
3. **Reading the file.** A day is several GB. Load it all into memory, stream it in chunks with `std::ifstream`, or memory-map it? Compressed (`.gz`): decompress once beforehand, or link zlib? What's the simplest thing that works for 18 Dec, and what would you change in milestone 3?
Decompress the file once beforehand, so no run has to decompress it again. Then stream it in chunks with `std::ifstream`, which is also closer to how a live feed arrives. In milestone 3, once I can measure throughput, I'll try memory-mapping or bigger buffers.
4. **Decoding big-endian integers.** How do you read a 2-, 4-, 6- or 8-byte big-endian number from a byte buffer **without undefined behaviour**? Why is `*reinterpret_cast<const std::uint32_t*>(p)` wrong (alignment, strict aliasing, byte order)? Look up `std::memcpy`, byte shifts, C++20 `std::endian` and C++23 `std::byteswap`. And how do you read a **6-byte** timestamp?
Build the number with shifts, one byte at a time, from the first (most significant) byte to the last:
```
read_be(p, n):            // p points at std::uint8_t bytes
    std::uint64_t value = 0
    for i in 0 .. n-1:
        value = (value << 8) | p[i]
    return value
```
- Each byte is 8 bits, so `value` moves left by 8 before each new byte goes into the low bits.
- One function reads 2-, 4-, 6- and 8-byte fields. There is no 48-bit type, so the 6-byte timestamp is `read_be(p, 6)` into a `std::uint64_t`, and the top 2 bytes stay 0.
- The bytes must be `std::uint8_t` (unsigned, exactly 8 bits). A signed `char` would turn `0xe4` into −28, which sets every high bit of `value` when it's combined with `|`.

`*reinterpret_cast<const std::uint32_t*>(p)` has three problems:
1. **Byte order.** It uses the CPU's byte order. On a little-endian CPU (x86), the bytes come out reversed: `00 00 02 58` reads as 1,476,526,080 instead of 600.
2. **Alignment (UB).** A `std::uint32_t` must start at an address divisible by 4, and fields in a message don't.
3. **Strict aliasing (UB).** Reading `char` storage through a `std::uint32_t*` is undefined behaviour.

Shifts avoid all three: they work on values, not memory, and they read one byte at a time.
5. **Symbols.** One `OrderBook` per symbol. How do you find a symbol's stock locate code (the `R` message)? How do you ignore every other symbol cheaply? Which container maps locate → book?
Use an std::vector<std::optional<OrderBook>> to map the locate code with the book. And an optional unordered_map<std::uint16_t, std::string> to map the locate code with the stock. Have a struct to parse R message and create a new orderbook for each new locate code in the R message only if the R's stock is one of the symbols I chose. The vector size will be set to 65536 slots once. Ignore the symbol: look up the locate, if it has no book then skip
6. **Replace needs the side.** ITCH's `U` message has no side field: the new order keeps the original's side. Your `replace(old_id, Order)` needs a full `Order`, including the side. Where does the side come from: a book query (e.g. `side_of(id)`), or a different `replace` signature?
Do a query for side_of(id) then put it in the new order.
7. **Executions as reductions.** `E`, `C` and `X` give shares **removed**, but `reduce` takes the **new** quantity. You'll compute `remaining − removed` with `remaining_qty`. What should happen if `remaining_qty` says the id is unknown?
record the first unknown id with its message number, count the rest, and report both at the end.
8. **Should `add` ever match during replay?** NASDAQ has already matched everything. An `A` message is what's left **resting**, and executions arrive separately as `E`/`C`. So during replay, `add` should return **no trades**. If it does return some, what does that tell you, and what do you do?
If it returns, there should be an input error which leaves 2 order matchable. I will record the message number and ids of the first one, count the rest, and report both at the end.
9. **Your rules vs real data.** Entry 22 requires strictly increasing ids, and entry 24 requires non-decreasing time. Does real ITCH satisfy both, for the symbols you pick? **Measure it first** (count violations on the real file) before building on it. If ids aren't increasing, what's your fallback (entry 22's alternatives)?
10. **Errors.** An unknown message type, a truncated final message, an execute for an unknown id. Which ones are fatal, and which are counted and skipped? (Entry 21: bad input vs bug.)
11. **Proving it's right.** What checks will you run? For example: the book is never crossed after any message; zero unknown-id events for your symbols; adds return no trades; the totals add up (shares added − executed − cancelled = shares resting at the end); print the top of book at a few times and spot-check it.
12. **Tests first.** Parser tests from **hand-built byte buffers** (one per message type, plus a truncated one); handler tests feeding message structs into a book; one small integration test on a slice of real data. **Never commit the data file.**
13. **Layout.** `src/` comes back. Where do the parser, the handler and a `main()` for the replay tool live? How does `orderbook` change in CMake (INTERFACE → a normal library)?

**`AddOrder` fields.** `A` and `F` both parse into this struct; `F`'s 4-byte MPID is skipped.
```cpp
struct AddOrder {
  std::uint16_t locate;
  std::uint16_t tracking;
  std::int64_t time;
  std::uint64_t id;
  Side side;
  std::int64_t shares;
  std::string stock;
  std::int64_t price;

  bool operator==(const AddOrder&) const = default;
};
```
- All conversions happen in the parser, so the struct already holds the engine's types.
- If the side byte is neither `B` nor `S`, the parser throws (bad input, rule 5).
- `stock` is a `std::string`. It's cheap: strings shorter than 16 characters fit in the short-string buffer and don't allocate. It's kept to double-check against the locate.
- To check whether a message is an `AddOrder`, use `std::holds_alternative<AddOrder>(msg)`.

**Choice.**
For R message, keep only locate and stock, because the replay only needs locate → symbol.

**Why.**

| Alternative | Why not here | When it would win |
|---|---|---|
| `std::variant` messages + `std::visit` | | |
| handler interface (virtual functions) | | |
| one big `switch` that parses and applies | | |
| load the whole file into memory | | |
| stream with `std::ifstream` | | |
| memory-map the file (`mmap`) | | |

**Revisit.** Milestone 3: replay throughput (messages per second) is the first benchmark.

**Interview answer.**

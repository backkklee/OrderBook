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

1. Every resting `Order` has `price > 0` and `remaining_qty > 0` (enforced by `Order`'s constructor; `fill()` on Friday).
2. No price level in `bids_` / `asks_` is empty: whoever removes the last order at a price erases the level.
3. Every resting order has exactly one entry in `ids_`, and every entry in `ids_` points at a resting order.
4. Order ids in the book are unique.
5. Within a level, list order = arrival order (time priority).
6. Until matching exists, the book may be crossed (best bid ≥ best ask). After matching: never.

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
- Quantity *will* change (fills), so it gets a controlled operation (`fill(qty)`, Friday) that enforces the rule, not a setter.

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
Status: NOTES
Code: `OrderBook::add`     Tests: `CrossingOrderRestsUntilMatching`, `DISABLED_FillOrder`

**Problem.** A buy at or above the best ask (or a sell at or below the best bid) should trade. Matching isn't built yet.
**Choice.** Rest the order for now. The matching expectation is written as a `DISABLED_` test.
**Why.** It keeps `add` simple and testable today, and the disabled test is a reminder that shows up in every ctest run.
**Crossing condition:** buy price ≥ best ask, or sell price ≤ best bid. (Buy 10 vs sell 11 does *not* cross.)

| Alternative | Why not here | When it would win |
|---|---|---|
| reject crossing orders | callers would need changing when matching lands | a "post-only" order type (real exchanges have these) |

**Revisit.** Friday: remove the `DISABLED_` prefix; `CrossingOrderRestsUntilMatching` must then change to expect a trade.

### 16. Cancel by id: hash map id → location
Status: NOTES
Code: `ids_`, `OrderBook::cancel`, `OrderBook::add`     Tests: `Cancel*`, `AddDuplicateId`, `AddCanceledID`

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
- Duplicate id on `add` → throw `std::invalid_argument`. Ignoring it would leave an order that can never be cancelled (the id map would point at a different order). Check **before** changing anything.

| Alternative | Why not here | When it would win |
|---|---|---|
| `std::map<id, ...>` | O(log n) and you don't need ids sorted | if you need ids in order (e.g. "list all orders") |
| linear search of every level | O(n) | tiny books |
| store side + price, then search the level for the id | O(level size) to find the node | if you can't store iterators (e.g. vector-based levels) |
| also store the map iterator to the level | more state to keep in sync | milestone 3: saves the O(log L) level lookup. It's safe because a level is erased only when its last order is gone, and by then no id entry refers to it. |

**Erase edge cases.** Last order in a level; the best level; the only order on a side; middle of a level; unknown id; cancel twice; reuse an id after cancel. All tested.
**Exception safety of `add` (see entry 21).** If the id insert throws after the `push_back`, the order is orphaned. Fix pending.
**Interview answer.**

### 17. Matching: price-time priority, partial fills, sweeps
Status: TODO (next)
Code:     Tests: `DISABLED_FillOrder`

**Problem.**
**Choice.**
**Why.** <!-- Order of operations, when a level is erased, how remaining quantity changes, what a Trade records, trade price (resting order's price). -->

| Alternative | Why not here | When it would win |
|---|---|---|
| pro-rata matching | | |
| match in a separate pass after `add` | | |

**Edge cases to cover.** partial fill / exact fill / multi-level sweep / incoming larger than the whole side / same-price time priority / cancel a partly filled order.
**Rules carried over from cancel:**
1. A fully filled order must leave `ids_` too (invariant 3). Put "remove an order" in **one private helper** used by both `cancel` and matching.
2. Erasing while iterating: `list.erase(it)` invalidates `it`. Use the iterator `erase` returns.
3. Erase a level when its last order fills (invariant 2).
**Interview answer.**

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
Code: `OrderBook::add`, `OrderBook::cancel`

**Three kinds of failure, three responses:**

| Kind | Example | Response |
|---|---|---|
| bad input from outside | duplicate id, price ≤ 0, unknown id | detect and report: throw, or return `false` |
| a bug inside the engine (broken invariant) | level missing in `cancel`; stale iterator in `ids_` | **don't "handle"**: the state is already corrupt. Prevent by design, catch early with `assert` and tests |
| resource failure | `std::bad_alloc` when a container grows | exception-safety guarantees |

**Exception-safety guarantees:**
- **nothrow:** never throws (`list::erase`, `map::erase(it)`, `unordered_map::erase(it)`). `cancel` can be `noexcept`.
- **strong:** if it throws, nothing changed. The target for `add`.
- **basic:** if it throws, invariants still hold, but the state may have changed.

**Interview answer.**
There are 3 kinds of failure that can occur in the code. First is the bad input from outside: duplicate id,  non-positive price which will throw and unknown id will return false. Second is the  broken invariant such as missing a level in bids or asks, a stale iterator in ids. I use assert instead of handling level missing because if the it occur, the order book is corrupted, which result in many other underlying problems - which is worse than stopping. I prevent it by erasing the levels once they empty or delete any id iterator that its order is erased. The assert is compiled out under NDEBUG so its a debug-time safety net, on release build I rely on prevention and testing. Last one is resource failure, I use try catch to ensure strong guarantee if there is any failure during push_back process or adding a new level to the book. If there is, the orderbook is rolled back by removing the level if it is empty and remove the id from the ids map then rethrow. Every steps that can throw is processed first then the non-throw function. Also the cancel function can't throw so it is marked noexcept.

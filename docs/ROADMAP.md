# Roadmap

Target: trading-systems / big tech software internships, applications July–September 2027.
Full plan lives in the "Internship Roadmap 2027" Claude Doc; this file is the copy Claude Code can read.

## Checkpoints
- [ ] 2026-12-04: A Tour of C++ finished; environment set up; order book core started
- [ ] 2026-12-18: Project 1 core book and ITCH replay working, with tests
- [ ] 2027-01-15: Project 1 benchmarked, optimised and multi-threaded; README published; resume updated
- [ ] 2027-02-26: Project 2 ingest and serve working
- [ ] 2027-04-30: Project 2 deployed and load-tested
- [ ] 2027-06-30: Resume final, 6 mock interviews done, target-role spreadsheet ready

## Project 1 milestones (this repo)
1. Core book: add, cancel, modify, match with price-time priority; full unit tests
2. Market data replay: parse NASDAQ TotalView-ITCH 5.0 sample files, rebuild the book for a few symbols
3. Measure, then optimise: p50/p99/p99.9 latency, cache-friendly structures, memory pools, no hot-path allocation; before/after table
4. Threading: lock-free SPSC ring buffer between feed and engine threads, core pinning, false-sharing analysis
5. Networking (stretch): UDP multicast feed simulator, TCP order-entry gateway, one simple market-making strategy
6. Write-up: README with architecture diagram, latency table, trade-offs

## This week (30 Nov – 6 Dec 2026): milestone 1
- [x] Mon: environment (Linux/WSL2, C++20, CMake, GoogleTest); repo skeleton; one passing test
- [x] Tue: `Order` type: `enum class Side`, tick prices, constructor validation, tests
- [x] Wed: `OrderBook::add()`, `best_bid()`, `best_ask()`
- [x] Thu: `cancel(id)` via hash map from id to list iterator; tests
- [x] Fri: matching: price-time priority, partial fills, multi-level sweeps, `Trade` records
- [ ] Sat: refactor, README skeleton, push to GitHub. Sun: rest

## This week (14 – 20 Dec 2026): finish milestone 1, then milestone 2 (ITCH replay)
Goal for the 18 Dec checkpoint: **replay one real ITCH day for 1–3 symbols and rebuild their books, with tests.** Optimisation and more symbols can wait.
- [ ] Tue 15: `reduce` + `replace` (DESIGN entry 23): decide the two open points, write tests, implement
- [ ] Wed 16: ITCH design (DESIGN entry 24); download one sample day and the ITCH 5.0 spec; parser tests from hand-built byte buffers (big-endian ints, length framing, Add/Delete)
- [ ] Thu 17: parser for the messages a book needs; per-symbol books; `src/` and a replay executable
- [ ] Fri 18: run on the real file for 1–3 symbols; sanity checks; README section; `/progress`
- [ ] Sat–Sun: buffer for slips. If on time: more symbols, and time the replay (a baseline for milestone 3)

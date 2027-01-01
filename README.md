# C++23 Limit Order Book & Matching Engine

A high-performance, single-threaded **Limit Order Book (LOB)** and **Price-Time Priority (FIFO)** matching engine written in modern C++23.

## Features
* **Price-Time Priority (FIFO) Matching:** Executes crossing orders at the best available price level first, respecting arrival order within each price level.
* **Order Types:** Supports `LIMIT` orders (resting unfilled quantity on the book) and `MARKET` orders (sweeping liquidity immediately and canceling unfilled remainders).
* **Priority-Aware Order Modification:** Reducing quantity at the same price preserves FIFO queue priority; price changes or quantity increases cancel and re-insert at the back of the queue.
* **Fixed-Point Integer Pricing:** Uses `int64_t` ticks/paise to eliminate floating-point rounding bugs.
* **Zero-Rehash `O(1)` Order Lookup:** Uses a direct-indexed `std::vector` instead of `std::unordered_map` to eliminate hash-table heap allocations and tail-latency spikes.

## Benchmark Results (100,000 Mixed Events)
Tested on WSL2 Ubuntu (`g++ -std=c++23 -O3 -march=native -DNDEBUG`) across a realistic stream of 70% limit/market orders, 20% cancellations, and 10% modifications:

| Metric | `v0.4` (`std::unordered_map`) | `v0.5` (Flat `std::vector`) | Improvement |
| :--- | :--- | :--- | :--- |
| **Throughput** | 2,361,046 ops/sec | **4,394,870 ops/sec** | **+86% (~1.86x)** |
| **p50 (Median) Latency** | 200 ns | **100 ns** | **2x faster** |
| **p99 Latency** | 1,100 ns | **600 ns** | **45% lower** |
| **p99.9 Tail Latency** | 11,600 ns | **3,900 ns** | **66% lower** |

## Project Structure
* `order_book.hpp` — Core `OrderBook` template implementation (`addOrder`, `cancelOrder`, `modifyOrder`).
* `limit_order_book.cpp` — 100,000-event randomized market simulation and `<chrono>` nanosecond latency benchmark.
* `tests.cpp` — Automated `<cassert>` unit test suite covering FIFO priority, partial fills, market sweeps, and modification rules.

## Build & Run

### Run Unit Tests
```bash
g++ -std=c++23 -Wall -Wextra -Werror -pedantic-errors -Wshadow -Wconversion -Wsign-conversion tests.cpp -o run_tests && ./run_tests
```

### Run Latency Benchmark
```bash
g++ -std=c++23 -O3 -march=native -DNDEBUG -Wall -Wextra -Werror -pedantic-errors -Wshadow -Wconversion -Wsign-conversion limit_order_book.cpp -o benchmark && ./benchmark
```

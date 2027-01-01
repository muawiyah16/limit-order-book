#include "order_book.hpp"
#include <algorithm>
#include <chrono>
#include <iostream>
#include <random>
#include <vector>

int main() {
    constexpr size_t kNumEvents = 100'000;
    OrderBook book(false); // Silent mode for accurate benchmarking

    std::mt19937_64 rng(42); // Fixed seed for reproducible benchmarks
    std::uniform_int_distribution<int> action_dist(1, 100);
    std::uniform_int_distribution<int> side_dist(0, 1);
    std::uniform_int_distribution<int64_t> price_dist(9950, 10050);
    std::uniform_int_distribution<uint32_t> qty_dist(1, 100);

    std::vector<long long> latencies_ns;
    latencies_ns.reserve(kNumEvents);

    uint64_t next_id = 1;
    auto total_start = std::chrono::steady_clock::now();

    for (size_t i = 0; i < kNumEvents; ++i) {
        int action = action_dist(rng);
        auto start = std::chrono::steady_clock::now();

        if (action <= 70 || next_id <= 10) {
            // 70% Add Order (65% Limit, 5% Market)
            Side side = (side_dist(rng) == 0) ? Side::BUY : Side::SELL;
            OrderType type = (action <= 65) ? OrderType::LIMIT : OrderType::MARKET;
            book.addOrder(next_id++, side, price_dist(rng), qty_dist(rng), type);
        } else if (action <= 90) {
            // 20% Cancel random recent order
            std::uniform_int_distribution<uint64_t> id_dist(1, next_id - 1);
            book.cancelOrder(id_dist(rng));
        } else {
            // 10% Modify random recent order
            std::uniform_int_distribution<uint64_t> id_dist(1, next_id - 1);
            book.modifyOrder(id_dist(rng), price_dist(rng), qty_dist(rng));
        }

        auto end = std::chrono::steady_clock::now();
        latencies_ns.push_back(
            std::chrono::duration_cast<std::chrono::nanoseconds>(end - start).count()
        );
    }

    auto total_end = std::chrono::steady_clock::now();
    double total_sec = std::chrono::duration<double>(total_end - total_start).count();

    std::sort(latencies_ns.begin(), latencies_ns.end());

    std::cout << "=== Limit Order Book Benchmark (" << kNumEvents << " events) ===\n"
              << "Active resting orders: " << book.activeOrderCount() << "\n"
              << "Throughput:            " << static_cast<uint64_t>(static_cast<double>(kNumEvents) / total_sec) << " ops/sec\n"
              << "p50 latency:           " << latencies_ns[kNumEvents * 50 / 100] << " ns\n"
              << "p99 latency:           " << latencies_ns[kNumEvents * 99 / 100] << " ns\n"
              << "p99.9 latency:         " << latencies_ns[kNumEvents * 999 / 1000] << " ns\n";

    return 0;
}

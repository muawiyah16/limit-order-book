#include <algorithm>
#include <chrono>
#include <cstdint>
#include <iostream>
#include <vector>

using OrderId = std::uint64_t;
using Price = std::int64_t;    // Fixed-point ticks (never use double for prices!)
using Quantity = std::uint32_t;

enum class Side : std::uint8_t { Buy, Sell };

struct Order {
    OrderId id;
    Price price;
    Quantity quantity;
    Side side;
};

int main() {
    constexpr std::size_t kNumOrders = 100'000;
    std::vector<long long> latencies_ns;
    latencies_ns.reserve(kNumOrders);

    // Warmup + nanosecond timing test
    for (std::size_t i = 0; i < kNumOrders; ++i) {
        auto start = std::chrono::steady_clock::now();

        Order order{i + 1, 10050, 10, Side::Buy};
        asm volatile("" : : "r,m"(order) : "memory"); // Prevent compiler from optimizing away

        auto end = std::chrono::steady_clock::now();
        latencies_ns.push_back(
            std::chrono::duration_cast<std::chrono::nanoseconds>(end - start).count()
        );
    }

    std::sort(latencies_ns.begin(), latencies_ns.end());
    std::cout << "C++20 HFT Environment Ready! (" << kNumOrders << " samples)\n"
              << "p50 latency:  " << latencies_ns[kNumOrders * 50 / 100] << " ns\n"
              << "p99 latency:  " << latencies_ns[kNumOrders * 99 / 100] << " ns\n";
    return 0;
}

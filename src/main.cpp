#include "matching_engine.hpp"

#include <chrono>
#include <iostream>
#include <random>
#include <thread>
#include <vector>

using namespace llme;

int main() {
    constexpr std::size_t order_count   = 100'000;
    constexpr std::size_t queue_capacity = 1'000'000;

    MatchingEngine engine(queue_capacity);

    std::atomic<std::uint64_t> trade_counter{0};
    engine.set_trade_handler([&](const Trade&) {
        trade_counter.fetch_add(1, std::memory_order_relaxed);
    });

    engine.start();

    std::mt19937_64 rng{std::random_device{}()};
    std::uniform_int_distribution<int> side_dist(0, 1);
    std::uniform_real_distribution<double> price_dist(99.0, 101.0);
    std::uniform_int_distribution<std::uint64_t> qty_dist(1, 1000);

    auto start_ts = std::chrono::steady_clock::now();

    for (std::size_t i = 0; i < order_count; ++i) {
        Order o;
        o.id       = static_cast<OrderId>(i + 1);
        o.symbol   = "ZOX"; // single-symbol simulation
        o.side     = side_dist(rng) == 0 ? Side::Buy : Side::Sell;
        o.type     = OrderType::Limit;
        o.price    = price_dist(rng);
        o.quantity = qty_dist(rng);

        auto err = engine.submit_order(o);
        if (err != ValidationError::None) {
            std::cerr << "Validation error for order " << o.id
                      << ": " << to_string(err) << "\n";
        }
    }

    // Give workers time to drain queue.
    engine.stop();

    auto end_ts = std::chrono::steady_clock::now();
    auto elapsed_us = std::chrono::duration_cast<std::chrono::microseconds>(end_ts - start_ts).count();
    double elapsed_sec = static_cast<double>(elapsed_us) / 1'000'000.0;
    double tps = static_cast<double>(order_count) / elapsed_sec;

    std::cout << "Processed " << order_count << " orders in "
              << elapsed_sec << " seconds\n";
    std::cout << "Throughput: " << static_cast<std::uint64_t>(tps)
              << " orders/sec\n";
    std::cout << "Trades generated: " << trade_counter.load() << "\n";

    return 0;
}


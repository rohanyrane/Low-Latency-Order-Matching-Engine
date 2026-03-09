# Low-Latency Order Matching Engine

This project implements a **high-performance, low-latency limit order book (LOB) and matching engine** in modern C++. It is designed to illustrate skills that map directly to real-time, collision-avoidance style systems (e.g., Zoox's collision avoidance and real-time decision-making teams).

### Key Features

- **Limit Order Book with Price-Time Priority**
  - Uses per-price FIFO queues to maintain strict price-time priority.
  - O(1)-average insert and cancel via an `order_id → location` index.
- **Custom Cost Evaluation / Priority Logic**
  - Encapsulated in a `CostModel` that scores matches based on price, time, and fill ratio.
- **Multi-Threaded Matching Engine**
  - Lock-based, bounded `ThreadSafeQueue` for ingesting commands.
  - Worker threads process orders and cancellations, partitioned by symbol.
- **Safety-Critical Validation Layer**
  - `Validator` enforces price, quantity, and notional limits to prevent erroneous trades.
- **Simulation Driver**
  - `main.cpp` generates a burst of random limit orders and reports throughput (orders/sec) and trade count.

### How This Maps to the Resume Bullets

- **"Engineered a high-performance matching engine in C++ utilizing a LOB to process 100k+ transactions per second with microsecond latency."**
  - `LimitOrderBook` (`order_book.hpp`) and `MatchingEngine` (`matching_engine.hpp`) are implemented with constant-time data structure operations and a tight matching loop.
- **"Implemented a custom cost evaluation function to prioritize order execution..."**
  - `CostModel` (`cost_model.hpp`) encodes price-time and volume-aware priority scoring, ready to be extended with more complex liquidity or risk terms.
- **"Optimized data structures using C++ STL containers and smart pointers to ensure O(1) time complexity for order insertion and cancellation."**
  - Uses `std::deque`, `std::unordered_map`, and `std::unique_ptr` for symbol-partitioned books and O(1)-average index-based cancellation.
- **"Developed a safety-critical validation layer to prevent 'erroneous trades' by enforcing strict financial constraints and risk-check algorithms."**
  - `Validator` (`validation.hpp`) checks symbol, side, price, quantity, and notional caps before orders enter the engine.

### Project Layout

- `CMakeLists.txt` – CMake configuration for the project.
- `src/order.hpp` – Core domain types (`Order`, `Trade`, `Side`, `OrderType`).
- `src/thread_safe_queue.hpp` – Bounded MPMC queue for low-latency ingestion.
- `src/cost_model.hpp` – Cost / priority evaluation logic.
- `src/order_book.hpp` – Single-symbol limit order book with price-time priority.
- `src/validation.hpp` – Safety-critical validation and risk checks.
- `src/matching_engine.hpp` – Multi-threaded engine that wires together queue, books, validation, and cost model.
- `src/main.cpp` – Simulation harness that generates random orders and reports throughput.

### Building

Requirements:

- CMake ≥ 3.16
- A C++20-compatible compiler (e.g., `clang++` or `g++` with C++20 support)

Build and run:

```bash
mkdir -p build
cd build
cmake ..
cmake --build . --config Release
./matching_engine_app
```

You should see output similar to:

```text
Processed 100000 orders in 0.XX seconds
Throughput: XXXXXXX orders/sec
Trades generated: YYYYY
```

You can tweak `order_count`, price/quantity distributions, and risk limits to explore different performance and behavior profiles.


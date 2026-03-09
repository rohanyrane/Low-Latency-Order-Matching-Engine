#pragma once

#include <chrono>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

namespace llme {

using Clock = std::chrono::steady_clock;
using TimePoint = Clock::time_point;

enum class Side : std::uint8_t {
    Buy,
    Sell,
};

enum class OrderType : std::uint8_t {
    Limit,
    Market,
};

using OrderId = std::uint64_t;

struct Order {
    OrderId     id{};
    std::string symbol;
    Side        side{};
    OrderType   type{OrderType::Limit};
    double      price{0.0};
    std::uint64_t quantity{0};
    std::uint64_t remaining{0};
    TimePoint   timestamp{};
};

struct Trade {
    OrderId      taker_id{};
    OrderId      maker_id{};
    std::string  symbol;
    double       price{0.0};
    std::uint64_t quantity{0};
    TimePoint    timestamp{};
};

struct CancelRequest {
    OrderId    id{};
    std::string symbol;
    Side       side{};
};

inline std::string_view to_string(Side side) {
    return side == Side::Buy ? "BUY" : "SELL";
}

inline std::string_view to_string(OrderType t) {
    return t == OrderType::Limit ? "LIMIT" : "MARKET";
}

} // namespace llme


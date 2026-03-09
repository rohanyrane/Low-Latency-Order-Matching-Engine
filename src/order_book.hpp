#pragma once

#include "cost_model.hpp"
#include "order.hpp"

#include <deque>
#include <functional>
#include <limits>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

namespace llme {

// Price level stores FIFO queue of orders to preserve time priority.
struct PriceLevel {
    double price{0.0};
    std::deque<Order> orders;
};

// Simple limit order book for a single symbol.
// - O(1) average-time lookup/removal for cancellation via hash map from order id.
// - Price-time priority via price levels + FIFO within each level.
class LimitOrderBook {
public:
    explicit LimitOrderBook(std::string symbol)
        : symbol_(std::move(symbol)) {}

    const std::string& symbol() const noexcept { return symbol_; }

    // Insert a new order into the book. Assumes validation already passed.
    void add_order(const Order& order) {
        auto& side_levels = levels_for_side(order.side);
        auto& level = side_levels[order.price];
        if (level.orders.empty()) {
            level.price = order.price;
        }
        level.orders.push_back(order);
        order_index_[order.id] = OrderLocation{
            .side  = order.side,
            .price = order.price,
            .position = static_cast<std::uint32_t>(level.orders.size() - 1)
        };
    }

    // Try to cancel an existing order in O(1) average time.
    bool cancel_order(OrderId id) {
        auto it = order_index_.find(id);
        if (it == order_index_.end()) {
            return false;
        }
        const auto loc = it->second;
        auto& levels = levels_for_side(loc.side);
        auto level_it = levels.find(loc.price);
        if (level_it == levels.end()) {
            order_index_.erase(it);
            return false;
        }

        auto& dq = level_it->second.orders;
        if (loc.position >= dq.size()) {
            order_index_.erase(it);
            return false;
        }

        // Swap-and-pop to keep O(1). Update index for moved order if needed.
        const auto moved_id = dq.back().id;
        std::swap(dq[loc.position], dq.back());
        dq.pop_back();

        if (loc.position < dq.size()) {
            // Update index for moved order.
            auto idx_it = order_index_.find(moved_id);
            if (idx_it != order_index_.end()) {
                idx_it->second.position = loc.position;
            }
        }

        if (dq.empty()) {
            levels.erase(level_it);
        }

        order_index_.erase(it);
        return true;
    }

    // Match an incoming aggressive order against the book, returning generated trades.
    std::vector<Trade> match(Order& incoming, const CostModel& model) {
        std::vector<Trade> trades;
        if (incoming.remaining == 0) {
            return trades;
        }

        if (incoming.side == Side::Buy) {
            match_buy(incoming, model, trades);
        } else {
            match_sell(incoming, model, trades);
        }
        return trades;
    }

    std::optional<double> best_bid() const noexcept {
        if (bids_.empty()) return std::nullopt;
        double best = std::numeric_limits<double>::lowest();
        for (const auto& [price, level] : bids_) {
            if (!level.orders.empty() && price > best) {
                best = price;
            }
        }
        if (best == std::numeric_limits<double>::lowest()) return std::nullopt;
        return best;
    }

    std::optional<double> best_ask() const noexcept {
        if (asks_.empty()) return std::nullopt;
        double best = std::numeric_limits<double>::max();
        for (const auto& [price, level] : asks_) {
            if (!level.orders.empty() && price < best) {
                best = price;
            }
        }
        if (best == std::numeric_limits<double>::max()) return std::nullopt;
        return best;
    }

private:
    struct OrderLocation {
        Side        side;
        double      price;
        std::uint32_t position;
    };

    using LevelMap = std::unordered_map<double, PriceLevel>;

    LevelMap& levels_for_side(Side side) {
        return side == Side::Buy ? bids_ : asks_;
    }

    const LevelMap& levels_for_side(Side side) const {
        return side == Side::Buy ? bids_ : asks_;
    }

    void match_buy(Order& incoming, const CostModel& model, std::vector<Trade>& trades) {
        while (incoming.remaining > 0) {
            auto best_price = best_ask();
            if (!best_price) break;
            if (incoming.type == OrderType::Limit && incoming.price < *best_price) break;

            auto level_it = asks_.find(*best_price);
            if (level_it == asks_.end() || level_it->second.orders.empty()) {
                asks_.erase(level_it);
                continue;
            }

            auto& level = level_it->second;
            auto& resting = level.orders.front();

            auto exec_qty = std::min(incoming.remaining, resting.remaining);
            Trade trade{
                .taker_id  = incoming.id,
                .maker_id  = resting.id,
                .symbol    = symbol_,
                .price     = level.price,
                .quantity  = exec_qty,
                .timestamp = Clock::now()
            };
            trades.push_back(trade);

            incoming.remaining -= exec_qty;
            resting.remaining -= exec_qty;

            if (resting.remaining == 0) {
                order_index_.erase(resting.id);
                level.orders.pop_front();
            } else {
                break;
            }

            if (level.orders.empty()) {
                asks_.erase(level_it);
            }
        }
    }

    void match_sell(Order& incoming, const CostModel& model, std::vector<Trade>& trades) {
        while (incoming.remaining > 0) {
            auto best_price = best_bid();
            if (!best_price) break;
            if (incoming.type == OrderType::Limit && incoming.price > *best_price) break;

            auto level_it = bids_.find(*best_price);
            if (level_it == bids_.end() || level_it->second.orders.empty()) {
                bids_.erase(level_it);
                continue;
            }

            auto& level = level_it->second;
            auto& resting = level.orders.front();

            auto exec_qty = std::min(incoming.remaining, resting.remaining);
            Trade trade{
                .taker_id  = incoming.id,
                .maker_id  = resting.id,
                .symbol    = symbol_,
                .price     = level.price,
                .quantity  = exec_qty,
                .timestamp = Clock::now()
            };
            trades.push_back(trade);

            incoming.remaining -= exec_qty;
            resting.remaining -= exec_qty;

            if (resting.remaining == 0) {
                order_index_.erase(resting.id);
                level.orders.pop_front();
            } else {
                break;
            }

            if (level.orders.empty()) {
                bids_.erase(level_it);
            }
        }
    }

    std::string symbol_;
    LevelMap    bids_;
    LevelMap    asks_;
    std::unordered_map<OrderId, OrderLocation> order_index_;
};

} // namespace llme


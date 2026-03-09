#pragma once

#include "cost_model.hpp"
#include "order_book.hpp"
#include "thread_safe_queue.hpp"
#include "validation.hpp"

#include <atomic>
#include <chrono>
#include <functional>
#include <memory>
#include <thread>
#include <unordered_map>
#include <variant>
#include <vector>

namespace llme {

enum class CommandType : std::uint8_t {
    NewOrder,
    CancelOrder,
    Shutdown,
};

struct NewOrderCommand {
    Order order;
};

struct CancelOrderCommand {
    CancelRequest cancel;
};

using CommandPayload = std::variant<NewOrderCommand, CancelOrderCommand>;

struct Command {
    CommandType   type;
    CommandPayload payload;
};

// Threaded matching engine:
// - Single producer API from the caller perspective.
// - One or more worker threads reading from a lock-based queue.
// - Per-symbol books to avoid lock contention between symbols.
class MatchingEngine {
public:
    using TradeHandler = std::function<void(const Trade&)>;

    explicit MatchingEngine(
        std::size_t queue_capacity = 1'000'000,
        std::size_t worker_count   = std::thread::hardware_concurrency())
        : queue_(queue_capacity),
          workers_(worker_count == 0 ? 1 : worker_count) {}

    ~MatchingEngine() {
        stop();
    }

    void start() {
        running_.store(true, std::memory_order_release);
        for (auto& t : workers_) {
            t = std::thread([this] { this->worker_loop(); });
        }
    }

    void stop() {
        bool expected = true;
        if (!running_.compare_exchange_strong(expected, false)) {
            return; // already stopped
        }
        // Push one shutdown command per worker to gracefully exit.
        for (std::size_t i = 0; i < workers_.size(); ++i) {
            Command cmd{CommandType::Shutdown, NewOrderCommand{Order{}}};
            queue_.push(std::move(cmd));
        }
        queue_.stop();
        for (auto& t : workers_) {
            if (t.joinable()) {
                t.join();
            }
        }
    }

    void set_trade_handler(TradeHandler handler) {
        trade_handler_ = std::move(handler);
    }

    // Public API: submit a new order. Returns a validation error code.
    ValidationError submit_order(Order order) {
        order.timestamp = Clock::now();
        order.remaining = order.quantity;
        auto err = validator_.validate(order);
        if (err != ValidationError::None) {
            return err;
        }
        Command cmd{
            .type    = CommandType::NewOrder,
            .payload = NewOrderCommand{std::move(order)}
        };
        queue_.push(std::move(cmd));
        return ValidationError::None;
    }

    void submit_cancel(const CancelRequest& cancel) {
        Command cmd{
            .type    = CommandType::CancelOrder,
            .payload = CancelOrderCommand{cancel}
        };
        queue_.push(std::move(cmd));
    }

private:
    using BookPtr = std::unique_ptr<LimitOrderBook>;

    void worker_loop() {
        while (running_.load(std::memory_order_acquire)) {
            auto cmd_opt = queue_.pop();
            if (!cmd_opt.has_value()) {
                continue;
            }
            auto cmd = std::move(*cmd_opt);
            if (cmd.type == CommandType::Shutdown) {
                break;
            }
            std::visit([this, &cmd](auto&& payload) {
                using T = std::decay_t<decltype(payload)>;
                if constexpr (std::is_same_v<T, NewOrderCommand>) {
                    this->handle_new_order(payload.order);
                } else if constexpr (std::is_same_v<T, CancelOrderCommand>) {
                    this->handle_cancel(payload.cancel);
                }
            }, cmd.payload);
        }
    }

    void handle_new_order(Order order) {
        auto& book = book_for_symbol(order.symbol);
        auto trades = book.match(order, cost_model_);
        if (order.remaining > 0 && order.type == OrderType::Limit) {
            book.add_order(order);
        }
        if (trade_handler_) {
            for (const auto& tr : trades) {
                trade_handler_(tr);
            }
        }
    }

    void handle_cancel(const CancelRequest& cancel) {
        auto it = books_.find(cancel.symbol);
        if (it == books_.end()) {
            return;
        }
        it->second->cancel_order(cancel.id);
    }

    LimitOrderBook& book_for_symbol(const std::string& symbol) {
        auto it = books_.find(symbol);
        if (it == books_.end()) {
            auto [inserted_it, _] =
                books_.emplace(symbol, std::make_unique<LimitOrderBook>(symbol));
            return *inserted_it->second;
        }
        return *it->second;
    }

    ThreadSafeQueue<Command> queue_;
    std::vector<std::thread> workers_;
    std::atomic<bool>        running_{false};

    std::unordered_map<std::string, BookPtr> books_;
    Validator    validator_{};
    CostModel    cost_model_{};
    TradeHandler trade_handler_{};
};

} // namespace llme


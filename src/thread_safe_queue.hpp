#pragma once

#include <condition_variable>
#include <mutex>
#include <optional>
#include <queue>

namespace llme {

// Simple bounded, multi-producer multi-consumer queue.
// Push and pop are O(1) and use a single mutex + condition variables.
template <typename T>
class ThreadSafeQueue {
public:
    explicit ThreadSafeQueue(std::size_t capacity)
        : capacity_(capacity) {}

    bool push(T value) {
        std::unique_lock lock(mutex_);
        not_full_cv_.wait(lock, [&] { return stopped_ || queue_.size() < capacity_; });
        if (stopped_) {
            return false;
        }
        queue_.push(std::move(value));
        not_empty_cv_.notify_one();
        return true;
    }

    std::optional<T> pop() {
        std::unique_lock lock(mutex_);
        not_empty_cv_.wait(lock, [&] { return stopped_ || !queue_.empty(); });
        if (queue_.empty()) {
            return std::nullopt;
        }
        T value = std::move(queue_.front());
        queue_.pop();
        not_full_cv_.notify_one();
        return value;
    }

    void stop() {
        {
            std::scoped_lock lock(mutex_);
            stopped_ = true;
        }
        not_empty_cv_.notify_all();
        not_full_cv_.notify_all();
    }

private:
    std::size_t              capacity_;
    std::queue<T>            queue_;
    std::mutex               mutex_;
    std::condition_variable  not_empty_cv_;
    std::condition_variable  not_full_cv_;
    bool                     stopped_{false};
};

} // namespace llme


#pragma once

#include "order.hpp"

namespace llme {

// Encapsulates cost / priority evaluation logic.
// You can evolve this to model more sophisticated liquidity costs.
class CostModel {
public:
    // Lower score = higher priority to execute.
    double score(const Order& incoming, const Order& resting) const noexcept {
        // Price-time priority encoded as:
        //  - primary: better price for the incoming side
        //  - secondary: older resting order gets priority
        double price_score = price_component(incoming, resting);

        // Encourage larger fills first to improve liquidity usage.
        double volume_score = volume_component(incoming, resting);

        // For now we just sum the components; you can tune weights.
        return price_score + volume_score;
    }

private:
    static double price_component(const Order& incoming, const Order& resting) noexcept {
        if (incoming.side == Side::Buy) {
            // Better (lower) score for lower execution price.
            return resting.price;
        }
        // Sell: better (lower) score for higher execution price (negative).
        return -resting.price;
    }

    static double volume_component(const Order& incoming, const Order& resting) noexcept {
        // Prefer resting orders that fully consume or nearly consume the incoming order.
        auto exec_qty = std::min(incoming.remaining, resting.remaining);
        if (exec_qty == 0) {
            return 1e6;
        }
        double fill_ratio = static_cast<double>(exec_qty) /
                            static_cast<double>(incoming.remaining);

        return 1.0 - fill_ratio; // closer to 0 is better.
    }
};

} // namespace llme


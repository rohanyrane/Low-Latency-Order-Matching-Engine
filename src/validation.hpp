#pragma once

#include "order.hpp"

#include <cstdint>
#include <string>
#include <string_view>

namespace llme {

struct RiskLimits {
    double       max_notional_per_order{1'000'000.0};
    std::uint64_t max_quantity_per_order{1'000'000};
    double       max_price{1'000'000.0};
};

enum class ValidationError {
    None = 0,
    InvalidSymbol,
    InvalidSide,
    InvalidPrice,
    InvalidQuantity,
    NotionalTooLarge,
};

inline std::string_view to_string(ValidationError e) {
    switch (e) {
    case ValidationError::None:             return "None";
    case ValidationError::InvalidSymbol:    return "InvalidSymbol";
    case ValidationError::InvalidSide:      return "InvalidSide";
    case ValidationError::InvalidPrice:     return "InvalidPrice";
    case ValidationError::InvalidQuantity:  return "InvalidQuantity";
    case ValidationError::NotionalTooLarge: return "NotionalTooLarge";
    }
    return "Unknown";
}

class Validator {
public:
    explicit Validator(RiskLimits limits = {}) : limits_(limits) {}

    ValidationError validate(const Order& o) const noexcept {
        if (o.symbol.empty()) {
            return ValidationError::InvalidSymbol;
        }
        if (o.side != Side::Buy && o.side != Side::Sell) {
            return ValidationError::InvalidSide;
        }
        if (o.type == OrderType::Limit) {
            if (o.price <= 0.0 || o.price > limits_.max_price) {
                return ValidationError::InvalidPrice;
            }
        }
        if (o.quantity == 0 || o.quantity > limits_.max_quantity_per_order) {
            return ValidationError::InvalidQuantity;
        }
        double notional = o.price * static_cast<double>(o.quantity);
        if (notional > limits_.max_notional_per_order) {
            return ValidationError::NotionalTooLarge;
        }
        return ValidationError::None;
    }

private:
    RiskLimits limits_;
};

} // namespace llme


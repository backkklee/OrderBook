#pragma once
#include<stdexcept>
#include<cstdint>
enum class Side { Buy, Sell };

class Order {
    
    private:
    
    uint64_t id_;
    Side side_;
    int64_t price_;
    int64_t original_qty_;
    int64_t remaining_qty_;
    int64_t time_;

    public:
    //Constructor
    Order(uint64_t id, Side side, int64_t price, int64_t original_qty, int64_t time) : 
    id_{id}, 
    side_{side}, 
    price_{price}, 
    original_qty_{original_qty}, 
    remaining_qty_{original_qty}, 
    time_{time} {
        // Validation for price
        if (price <= 0) {
            throw std::invalid_argument{"invalid price"};
        }
        // Validation for quantity
        if (original_qty <= 0) {
            throw std::invalid_argument{"invalid quantity"};
        }
    }

    // Getters
    uint64_t id() const {
        return id_;
    }

    Side side() const {
        return side_;
    }

    int64_t price() const {
        return price_;
    }

    int64_t original_qty() const {
        return original_qty_;
    }

    int64_t remaining_qty() const {
        return remaining_qty_;
    }

    int64_t time() const {
        return time_;
    }
};
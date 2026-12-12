#pragma once
#include <cstdint>
#include <stdexcept>

namespace orderbook {

enum class Side { Buy, Sell };

class Order {
 public:
  Order(std::uint64_t id, Side side, std::int64_t price, std::int64_t original_qty,
        std::int64_t time)
      : id_{id}
      , side_{side}
      , price_{price}
      , original_qty_{original_qty}
      , remaining_qty_{original_qty}
      , time_{time} {
    if (price <= 0) {
      throw std::invalid_argument{"invalid price"};
    }

    if (original_qty <= 0) {
      throw std::invalid_argument{"invalid quantity"};
    }
  }

  std::uint64_t id() const { return id_; }

  Side side() const { return side_; }

  std::int64_t price() const { return price_; }

  std::int64_t original_qty() const { return original_qty_; }

  std::int64_t remaining_qty() const { return remaining_qty_; }

  std::int64_t time() const { return time_; }

  void fill(std::int64_t qty) {
    if (qty <= 0 || qty > remaining_qty_) {
      throw std::invalid_argument{"invalid quantity"};
    }
    remaining_qty_ -= qty;
  }

 private:
  std::uint64_t id_;
  Side side_;
  std::int64_t price_;
  std::int64_t original_qty_;
  std::int64_t remaining_qty_;
  std::int64_t time_;
};

}  // namespace orderbook

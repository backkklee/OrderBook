#pragma once
#include <cstdint>
#include <functional>
#include <list>
#include <map>
#include <optional>
#include <utility>
#include "order.hpp"

class OrderBook {
 public:
  void add(Order o) {
    if (o.side() == Side::Buy) {
      bids_[o.price()].push_back(std::move(o));
    } else {
      asks_[o.price()].push_back(std::move(o));
    }
  }

  std::optional<std::int64_t> best_bid() const {
    return bids_.empty() ? std::nullopt : std::optional<std::int64_t>{bids_.begin()->first};
  }

  std::optional<std::int64_t> best_ask() const {
    return asks_.empty() ? std::nullopt : std::optional<std::int64_t>{asks_.begin()->first};
  }

  std::optional<std::uint64_t> next_to_fill(Side side) const {
    auto front_id = [](const auto& levels) -> std::optional<std::uint64_t> {
      if (levels.empty()) return std::nullopt;
      return levels.begin()->second.front().id();
    };
    return (side == Side::Buy) ? front_id(bids_) : front_id(asks_);
  }

 private:
  std::map<std::int64_t, std::list<Order>, std::greater<std::int64_t>> bids_;
  std::map<std::int64_t, std::list<Order>> asks_;
};

#pragma once
#include <cstdint>
#include <functional>
#include <list>
#include <map>
#include <optional>
#include <stdexcept>
#include <unordered_map>
#include <utility>
#include "order.hpp"

class OrderBook {
 public:
  void add(Order o) {
    if (ids_.count(o.id())) {
      throw std::invalid_argument{"duplicate order id"};
    }

    std::uint64_t id = o.id();
    std::int64_t price = o.price();
    if (o.side() == Side::Buy) {
      auto& level = bids_[price];
      level.push_back(std::move(o));
      ids_[id] = std::prev(level.end());
    } else {
      auto& level = asks_[price];
      level.push_back(std::move(o));
      ids_[id] = std::prev(level.end());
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

  [[nodiscard]] bool cancel(std::uint64_t id) {
    auto found = ids_.find(id);

    if (found == ids_.end()) {
      return false;
    }

    auto it = found->second;
    auto erase_o = [](auto& levels, std::int64_t price, const auto& order_it) {
      // Remove the order from the list
      auto level = levels.find(price);
      level->second.erase(order_it);
      // Remove the level if it is empty
      if (level->second.empty()) {
        levels.erase(level);
      }
    };

    if (it->side() == Side::Buy) {
      erase_o(bids_, it->price(), it);
    } else {
      erase_o(asks_, it->price(), it);
    }

    ids_.erase(found);
    return true;
  }

 private:
  std::unordered_map<std::uint64_t, std::list<Order>::iterator> ids_;
  std::map<std::int64_t, std::list<Order>, std::greater<std::int64_t>> bids_;
  std::map<std::int64_t, std::list<Order>> asks_;
};

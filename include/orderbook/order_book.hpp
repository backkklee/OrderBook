#pragma once
#include <cassert>
#include <cstdint>
#include <functional>
#include <list>
#include <map>
#include <optional>
#include <stdexcept>
#include <unordered_map>
#include <utility>
#include <vector>
#include "order.hpp"

struct Trade {
  std::uint64_t buy_id;
  std::uint64_t sell_id;
  std::int64_t price;
  std::int64_t qty;
  std::int64_t time;

  bool operator==(const Trade&) const = default;
};

class OrderBook {
 public:
  std::vector<Trade> add(Order o) {
    std::uint64_t id = o.id();
    if (id <= last_id_) {
      throw std::invalid_argument{"invalid id"};
    }

    Side side = o.side();
    std::int64_t price = o.price();
    auto add_order = [&](auto& levels) {
      [[maybe_unused]] auto [slot, inserted] = ids_.try_emplace(id);
      assert(inserted);
      try {
        auto& level = levels[price];
        level.push_back(std::move(o));
        slot->second = std::prev(level.end());
      } catch (...) {
        auto level = levels.find(price);
        if (level != levels.end() && level->second.empty()) {
          levels.erase(level);
        }
        ids_.erase(slot);
        throw;
      }
    };
    if (side == Side::Buy) {
      add_order(bids_);
    } else {
      add_order(asks_);
    }
    last_id_ = id;
    return {};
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

  [[nodiscard]] bool cancel(std::uint64_t id) noexcept {
    auto found = ids_.find(id);

    if (found == ids_.end()) {
      return false;
    }

    remove_order(found);

    return true;
  }

 private:
  using OrderList = std::list<Order>;
  using IdMap = std::unordered_map<std::uint64_t, OrderList::iterator>;

  void remove_order(IdMap::iterator ids_it) noexcept {
    assert(ids_it != ids_.end());
    auto it = ids_it->second;
    Side side = it->side();
    std::int64_t price = it->price();
    auto remover = [&](auto& levels) {
      // Remove the order from the list
      auto level = levels.find(price);
      // Check if cant find level only when invariant broke
      assert(level != levels.end());
      level->second.erase(it);
      // Remove the level if it is empty
      if (level->second.empty()) {
        levels.erase(level);
      }
    };
    if (side == Side::Buy) {
      remover(bids_);
    } else {
      remover(asks_);
    }
    ids_.erase(ids_it);
  }

  std::uint64_t last_id_ = 0;
  IdMap ids_;
  std::map<std::int64_t, OrderList, std::greater<std::int64_t>> bids_;
  std::map<std::int64_t, OrderList> asks_;
};

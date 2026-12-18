#pragma once
#include <algorithm>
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

namespace orderbook {

struct Trade {
  std::uint64_t buy_id;
  std::uint64_t sell_id;
  std::int64_t price;
  std::int64_t qty;
  std::int64_t time;

  bool operator==(const Trade&) const = default;
};
using TradeVector = std::vector<Trade>;

class OrderBook {
 public:
  TradeVector add(Order o) {
    TradeVector trades;
    std::uint64_t id = o.id();
    std::int64_t time = o.time();
    if (id <= last_id_) {
      throw std::invalid_argument{"invalid id"};
    }
    if (time < last_time_) {
      throw std::invalid_argument{"invalid time"};
    }

    last_id_ = id;
    last_time_ = time;
    Side side = o.side();
    std::int64_t price = o.price();

    if (side == Side::Buy) {
      trades = match(asks_, o);
    } else {
      trades = match(bids_, o);
    }

    if (o.remaining_qty() == 0) {
      return trades;
    }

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
    return trades;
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

  std::optional<std::int64_t> remaining_qty(std::uint64_t id) const noexcept {
    auto found = ids_.find(id);

    if (found == ids_.end()) {
      return std::nullopt;
    }

    return found->second->remaining_qty();
  }

  std::optional<Side> side_of(std::uint64_t id) const noexcept {
    auto found = ids_.find(id);

    if (found == ids_.end()) {
      return std::nullopt;
    }

    return found->second->side();
  }

  [[nodiscard]] bool reduce(std::uint64_t id, std::int64_t new_qty) {
    if (new_qty < 0) {
      throw std::invalid_argument{"negative reduce quantity"};
    }

    auto found = ids_.find(id);

    if (found == ids_.end()) {
      return false;
    }

    std::int64_t remain_qty = found->second->remaining_qty();
    if (new_qty >= remain_qty) {
      throw std::invalid_argument{"over reduce quantity"};
    }

    if (new_qty == 0) {
      remove_order(found);
      return true;
    }

    found->second->fill(remain_qty - new_qty);

    return true;
  }

  [[nodiscard]] std::optional<TradeVector> replace(std::uint64_t id, Order o) {
    auto found = ids_.find(id);

    if (found == ids_.end()) {
      return std::nullopt;
    }

    auto order = found->second;

    if (order->side() != o.side()) {
      throw std::invalid_argument{"can't replace to different side"};
    }
    auto trades = add(std::move(o));
    // Relook up incase add trigger rehashing for ids_ which makes found invalid
    remove_order(ids_.find(id));

    return trades;
  }

 private:
  using OrderList = std::list<Order>;
  using IdMap = std::unordered_map<std::uint64_t, OrderList::iterator>;

  TradeVector match(auto& levels, Order& o) {
    TradeVector trades;
    auto comp = levels.key_comp();
    // stop once the incoming price sorts ahead of the best price (best is worse)
    while (!levels.empty() && !comp(o.price(), levels.begin()->first)) {
      Order& fill_order = levels.begin()->second.front();
      std::int64_t filled = std::min(o.remaining_qty(), fill_order.remaining_qty());
      // Different for buy and sell side.
      if (o.side() == Side::Buy) {
        trades.emplace_back(o.id(), fill_order.id(), fill_order.price(), filled, o.time());
      } else {
        trades.emplace_back(fill_order.id(), o.id(), fill_order.price(), filled, o.time());
      }
      fill_order.fill(filled);
      o.fill(filled);
      // Empty fill_order
      if (fill_order.remaining_qty() == 0) {
        remove_order(ids_.find(fill_order.id()));
      }
      // Empty incoming order
      if (o.remaining_qty() == 0) {
        break;
      }
    }
    return trades;
  }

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
  std::int64_t last_time_ = 0;
  IdMap ids_;
  std::map<std::int64_t, OrderList, std::greater<std::int64_t>> bids_;
  std::map<std::int64_t, OrderList> asks_;
};

}  // namespace orderbook

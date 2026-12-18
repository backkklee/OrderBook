#pragma once
#include <cstdint>
#include <string>
#include <variant>
#include "orderbook/order.hpp"

namespace orderbook {
// Type A and F
struct AddOrder {
  std::uint16_t locate;
  std::uint16_t tracking;
  std::int64_t time;
  std::uint64_t id;
  Side side;
  std::int64_t shares;
  std::string stock;
  std::int64_t price;

  bool operator==(const AddOrder&) const = default;
};
// Type E
struct ExecuteOrder {
  std::uint16_t locate;
  std::uint16_t tracking;
  std::int64_t time;
  std::uint64_t id;
  std::int64_t shares;
  std::uint64_t match;

  bool operator==(const ExecuteOrder&) const = default;
};
// Type C
struct ExecutePriceOrder {
  std::uint16_t locate;
  std::uint16_t tracking;
  std::int64_t time;
  std::uint64_t id;
  std::int64_t shares;
  std::uint64_t match;
  char printable;
  std::int64_t price;

  bool operator==(const ExecutePriceOrder&) const = default;
};
// Type X
struct CancelOrder {
  std::uint16_t locate;
  std::uint16_t tracking;
  std::int64_t time;
  std::uint64_t id;
  std::int64_t cancel_shares;

  bool operator==(const CancelOrder&) const = default;
};
// Type D
struct DeleteOrder {
  std::uint16_t locate;
  std::uint16_t tracking;
  std::int64_t time;
  std::uint64_t id;

  bool operator==(const DeleteOrder&) const = default;
};
// Type U
struct ReplaceOrder {
  std::uint16_t locate;
  std::uint16_t tracking;
  std::int64_t time;
  std::uint64_t old_id;
  std::uint64_t new_id;
  std::int64_t shares;
  std::int64_t price;

  bool operator==(const ReplaceOrder&) const = default;
};

// Type R
struct StockDirectory {
  std::uint16_t locate;
  std::uint16_t tracking;
  std::int64_t time;
  std::string stock;

  bool operator==(const StockDirectory&) const = default;
};

using Message = std::variant<std::monostate, AddOrder, ExecuteOrder, ExecutePriceOrder, CancelOrder,
                             DeleteOrder, ReplaceOrder, StockDirectory>;

std::uint64_t read_be(const std::uint8_t* p, int n);
Message parse_message(const std::uint8_t* p, int n);

}  // namespace orderbook

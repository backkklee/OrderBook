#include "orderbook/itch.hpp"
#include <cassert>
#include <cstdint>
#include <stdexcept>
#include <string>
#include <utility>

namespace {
std::string read_string(const std::uint8_t* p, int n) {
  const char* s = reinterpret_cast<const char*>(p);
  return std::string(s, n);
}

}  // namespace
namespace orderbook {

std::uint64_t read_be(const std::uint8_t* p, int n) {
  assert(n <= 8);
  assert(n >= 1);
  std::uint64_t value = 0;
  for (int i = 0; i < n; ++i) {
    value = (value << 8) | p[i];
  }
  return value;
}

Message parse_message(const std::uint8_t* p, int n) {
  // Check length
  if (n < 11) {
    throw std::invalid_argument{"length too short"};
  }
  char type = p[0];
  std::uint16_t locate = static_cast<std::uint16_t>(read_be(p + 1, 2));
  std::uint16_t tracking = static_cast<std::uint16_t>(read_be(p + 3, 2));
  std::int64_t time = static_cast<std::int64_t>(read_be(p + 5, 6));

  auto check_length = [&](int expected) {
    if (n != expected) {
      throw std::invalid_argument{"wrong length"};
    }
  };

  auto parse_add = [&](int expected) {
    check_length(expected);
    std::uint64_t id = read_be(p + 11, 8);
    if (p[19] != 'B' && p[19] != 'S') {
      throw std::invalid_argument{"invalid side"};
    }
    Side side = (p[19] == 'B') ? Side::Buy : Side::Sell;
    std::int64_t shares = static_cast<std::int64_t>(read_be(p + 20, 4));
    std::string stock = read_string(p + 24, 8);
    std::int64_t price = static_cast<std::int64_t>(read_be(p + 32, 4));
    return AddOrder{locate, tracking, time, id, side, shares, std::move(stock), price};
  };

  switch (type) {
    case 'A':
      return parse_add(36);

    case 'F':
      return parse_add(40);

    case 'E': {
      check_length(31);
      std::uint64_t id = read_be(p + 11, 8);
      std::int64_t shares = static_cast<std::int64_t>(read_be(p + 19, 4));
      std::uint64_t match = read_be(p + 23, 8);
      return ExecuteOrder{locate, tracking, time, id, shares, match};
    }

    case 'C': {
      check_length(36);
      std::uint64_t id = read_be(p + 11, 8);
      std::int64_t shares = static_cast<std::int64_t>(read_be(p + 19, 4));
      std::uint64_t match = read_be(p + 23, 8);
      char printable = p[31];
      if (printable != 'N' && printable != 'Y') {
        throw std::invalid_argument{"bad printable"};
      }
      std::int64_t price = static_cast<std::int64_t>(read_be(p + 32, 4));
      return ExecutePriceOrder{locate, tracking, time, id, shares, match, printable, price};
    }

    case 'X': {
      check_length(23);
      std::uint64_t id = read_be(p + 11, 8);
      std::int64_t shares = static_cast<std::int64_t>(read_be(p + 19, 4));
      return CancelOrder{locate, tracking, time, id, shares};
    }

    case 'D': {
      check_length(19);
      std::uint64_t id = read_be(p + 11, 8);
      return DeleteOrder{locate, tracking, time, id};
    }

    case 'U': {
      check_length(35);
      std::uint64_t id = read_be(p + 11, 8);
      std::uint64_t new_id = read_be(p + 19, 8);
      std::int64_t shares = static_cast<std::int64_t>(read_be(p + 27, 4));
      std::int64_t price = static_cast<std::int64_t>(read_be(p + 31, 4));
      return ReplaceOrder{locate, tracking, time, id, new_id, shares, price};
    }

    case 'R': {
      check_length(39);
      std::string stock = read_string(p + 11, 8);
      return StockDirectory{locate, tracking, time, std::move(stock)};
    }

    default:
      return std::monostate{};
  }
}

}  // namespace orderbook

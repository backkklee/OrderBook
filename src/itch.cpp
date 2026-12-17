#include "orderbook/itch.hpp"
#include <cassert>
#include <cstdint>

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

}  // namespace orderbook

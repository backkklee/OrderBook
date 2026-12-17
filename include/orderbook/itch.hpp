#pragma once
#include <cstdint>

namespace orderbook {
std::uint64_t read_be(const std::uint8_t* p, int n);
}

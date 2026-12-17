#include <gtest/gtest.h>

#include <cstdint>
#include <limits>
#include <vector>
#include "orderbook/itch.hpp"

using namespace orderbook;

// Test vectors come from the first `A` message of the 01302019 sample day:
//   41 01 e4 00 00 0d 18 c2 eb 22 4b 00 00 00 00 00 00 23 2d 53
//   00 00 02 58 41 52 47 58 20 20 20 20 00 10 5d d8
// (type, locate, tracking, timestamp(6), ref(8), side, shares, stock(8), price)

TEST(ReadBe, TwoBytes) {
  const std::vector<std::uint8_t> bytes{0x01, 0xe4};
  EXPECT_EQ(read_be(bytes.data(), 2), 484u);
}

TEST(ReadBe, FourBytes) {
  const std::vector<std::uint8_t> bytes{0x00, 0x00, 0x02, 0x58};
  EXPECT_EQ(read_be(bytes.data(), 4), 600u);
}

TEST(ReadBe, SixByteTimestamp) {
  const std::vector<std::uint8_t> bytes{0x0d, 0x18, 0xc2, 0xeb, 0x22, 0x4b};
  EXPECT_EQ(read_be(bytes.data(), 6), 14400000565835u);
}

TEST(ReadBe, HighBitSet) {
  const std::vector<std::uint8_t> bytes{0xc2, 0x4b};
  EXPECT_EQ(read_be(bytes.data(), 2), 49739u);
}

TEST(ReadBe, EightBytes) {
  const std::vector<std::uint8_t> bytes{0x01, 0x23, 0x45, 0x67, 0x89, 0xab, 0xcd, 0xef};
  EXPECT_EQ(read_be(bytes.data(), 8), 0x0123456789abcdefu);
}

TEST(ReadBe, PriceFromMessage) {
  const std::vector<std::uint8_t> bytes{
      0x41,                                            // [0]      type 'A'
      0x01, 0xe4,                                      // [1, 2]   locate
      0x00, 0x00,                                      // [3, 4]   tracking
      0x0d, 0x18, 0xc2, 0xeb, 0x22, 0x4b,              // [5, 10]  timestamp
      0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x23, 0x2d,  // [11, 18] order ref
      0x53,                                            // [19]     side 'S'
      0x00, 0x00, 0x02, 0x58,                          // [20, 23] shares
      0x41, 0x52, 0x47, 0x58, 0x20, 0x20, 0x20, 0x20,  // [24, 31] stock "ARGX    "
      0x00, 0x10, 0x5d, 0xd8,                          // [32, 35] price
  };
  EXPECT_EQ(read_be(bytes.data() + 32, 4), 1072600u);
}

#include <gtest/gtest.h>

#include <cassert>
#include <cstdint>
#include <stdexcept>
#include <variant>
#include <vector>
#include "orderbook/itch.hpp"

using namespace orderbook;

TEST(ParseMessage, AddOrder) {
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
  Message msg = parse_message(bytes.data(), 36);
  ASSERT_TRUE(std::holds_alternative<AddOrder>(msg));
  EXPECT_EQ(std::get<AddOrder>(msg),
            (AddOrder{484, 0, 14400000565835, 9005, Side::Sell, 600, "ARGX    ", 1072600}));
}

TEST(ParseMessage, AddOrderBadSide) {
  const std::vector<std::uint8_t> bytes{
      0x41,                                            // [0]      type 'A'
      0x01, 0xe4,                                      // [1, 2]   locate
      0x00, 0x00,                                      // [3, 4]   tracking
      0x0d, 0x18, 0xc2, 0xeb, 0x22, 0x4b,              // [5, 10]  timestamp
      0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x23, 0x2d,  // [11, 18] order ref
      0x58,                                            // [19]     side 'S'
      0x00, 0x00, 0x02, 0x58,                          // [20, 23] shares
      0x41, 0x52, 0x47, 0x58, 0x20, 0x20, 0x20, 0x20,  // [24, 31] stock "ARGX    "
      0x00, 0x10, 0x5d, 0xd8,                          // [32, 35] price
  };
  EXPECT_THROW(parse_message(bytes.data(), 36), std::invalid_argument);
}

TEST(ParseMessage, AddOrderWrongLength) {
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
  EXPECT_THROW(parse_message(bytes.data(), 35), std::invalid_argument);
}

TEST(ParseMessage, AddOrderTypeF) {
  const std::vector<std::uint8_t> bytes{
      0x46,                                            // [0]      type 'F'
      0x01, 0xe4,                                      // [1, 2]   locate
      0x00, 0x00,                                      // [3, 4]   tracking
      0x0d, 0x18, 0xc2, 0xeb, 0x22, 0x4b,              // [5, 10]  timestamp
      0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x23, 0x2d,  // [11, 18] order ref
      0x53,                                            // [19]     side 'S'
      0x00, 0x00, 0x02, 0x58,                          // [20, 23] shares
      0x41, 0x52, 0x47, 0x58, 0x20, 0x20, 0x20, 0x20,  // [24, 31] stock "ARGX    "
      0x00, 0x10, 0x5d, 0xd8,                          // [32, 35] price
      0x4c, 0x45, 0x48, 0x4d,                          // [36, 39] MPID attribute
  };
  Message msg = parse_message(bytes.data(), 40);
  ASSERT_TRUE(std::holds_alternative<AddOrder>(msg));
  EXPECT_EQ(std::get<AddOrder>(msg),
            (AddOrder{484, 0, 14400000565835, 9005, Side::Sell, 600, "ARGX    ", 1072600}));
}

// Real messages from the 01302019 sample day: the first of each type in the file.

TEST(ParseMessage, SkippedTypeReturnsMonostate) {
  // Message #1 of the day: System Event 'O' (start of messages).
  const std::vector<std::uint8_t> bytes{
      0x53,                                // [0]      type 'S'
      0x00, 0x00,                          // [1, 2]   locate
      0x00, 0x00,                          // [3, 4]   tracking
      0x0a, 0x0a, 0x60, 0xaa, 0xdb, 0x93,  // [5, 10]  timestamp
      0x4f,                                // [11]     event code 'O'
  };
  Message msg = parse_message(bytes.data(), 12);
  EXPECT_TRUE(std::holds_alternative<std::monostate>(msg));
}

TEST(ParseMessage, TooShort) {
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
  EXPECT_THROW(parse_message(bytes.data(), 4), std::invalid_argument);
}

TEST(ParseMessage, ExecuteOrder) {
  const std::vector<std::uint8_t> bytes{
      0x45,                                            // [0]      type 'E'
      0x21, 0x7d,                                      // [1, 2]   locate
      0x00, 0x02,                                      // [3, 4]   tracking
      0x0d, 0x18, 0xc9, 0xb2, 0x92, 0x6c,              // [5, 10]  timestamp
      0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xe0,  // [11, 18] order ref
      0x00, 0x00, 0x00, 0x51,                          // [19, 22] executed shares
      0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x44, 0x0d,  // [23, 30] match number
  };
  Message msg = parse_message(bytes.data(), 31);
  ASSERT_TRUE(std::holds_alternative<ExecuteOrder>(msg));
  EXPECT_EQ(std::get<ExecuteOrder>(msg), (ExecuteOrder{8573, 2, 14400114299500, 224, 81, 17421}));
}

TEST(ParseMessage, ExecuteOrderWrongLength) {
  const std::vector<std::uint8_t> bytes{
      0x45,                                            // [0]      type 'E'
      0x21, 0x7d,                                      // [1, 2]   locate
      0x00, 0x02,                                      // [3, 4]   tracking
      0x0d, 0x18, 0xc9, 0xb2, 0x92, 0x6c,              // [5, 10]  timestamp
      0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xe0,  // [11, 18] order ref
      0x00, 0x00, 0x00, 0x51,                          // [19, 22] executed shares
      0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x44, 0x0d,  // [23, 30] match number
  };
  EXPECT_THROW(parse_message(bytes.data(), 30), std::invalid_argument);
}

TEST(ParseMessage, ExecutePriceOrder) {
  const std::vector<std::uint8_t> bytes{
      0x43,                                            // [0]      type 'C'
      0x1a, 0x85,                                      // [1, 2]   locate
      0x00, 0x01,                                      // [3, 4]   tracking
      0x1c, 0x8c, 0x63, 0xdd, 0x59, 0xfd,              // [5, 10]  timestamp
      0x00, 0x00, 0x00, 0x00, 0x00, 0x53, 0x11, 0x97,  // [11, 18] order ref
      0x00, 0x00, 0x00, 0x64,                          // [19, 22] executed shares
      0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xb9, 0xe7,  // [23, 30] match number
      0x4e,                                            // [31]     printable 'N'
      0x00, 0x0a, 0xd7, 0x64,                          // [32, 35] execution price
  };
  Message msg = parse_message(bytes.data(), 36);
  ASSERT_TRUE(std::holds_alternative<ExecutePriceOrder>(msg));
  EXPECT_EQ(std::get<ExecutePriceOrder>(msg),
            (ExecutePriceOrder{6789, 1, 31389296450045, 5443991, 100, 47591, 'N', 710500}));
}

TEST(ParseMessage, ExecutePriceOrderBadPrintable) {
  const std::vector<std::uint8_t> bytes{
      0x43,                                            // [0]      type 'C'
      0x1a, 0x85,                                      // [1, 2]   locate
      0x00, 0x01,                                      // [3, 4]   tracking
      0x1c, 0x8c, 0x63, 0xdd, 0x59, 0xfd,              // [5, 10]  timestamp
      0x00, 0x00, 0x00, 0x00, 0x00, 0x53, 0x11, 0x97,  // [11, 18] order ref
      0x00, 0x00, 0x00, 0x64,                          // [19, 22] executed shares
      0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xb9, 0xe7,  // [23, 30] match number
      0x41,                                            // [31]     printable 'A' (invalid)
      0x00, 0x0a, 0xd7, 0x64,                          // [32, 35] execution price
  };
  EXPECT_THROW(parse_message(bytes.data(), 36), std::invalid_argument);
}

TEST(ParseMessage, ExecutePriceOrderWrongLength) {
  const std::vector<std::uint8_t> bytes{
      0x43,                                            // [0]      type 'C'
      0x1a, 0x85,                                      // [1, 2]   locate
      0x00, 0x01,                                      // [3, 4]   tracking
      0x1c, 0x8c, 0x63, 0xdd, 0x59, 0xfd,              // [5, 10]  timestamp
      0x00, 0x00, 0x00, 0x00, 0x00, 0x53, 0x11, 0x97,  // [11, 18] order ref
      0x00, 0x00, 0x00, 0x64,                          // [19, 22] executed shares
      0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xb9, 0xe7,  // [23, 30] match number
      0x4e,                                            // [31]     printable 'N'
      0x00, 0x0a, 0xd7, 0x64,                          // [32, 35] execution price
  };
  EXPECT_THROW(parse_message(bytes.data(), 35), std::invalid_argument);
}

TEST(ParseMessage, CancelOrder) {
  const std::vector<std::uint8_t> bytes{
      0x58,                                            // [0]      type 'X'
      0x14, 0x6c,                                      // [1, 2]   locate
      0x00, 0x00,                                      // [3, 4]   tracking
      0x0d, 0x18, 0xc6, 0xa4, 0xce, 0x94,              // [5, 10]  timestamp
      0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x5b, 0x73,  // [11, 18] order ref
      0x00, 0x00, 0x01, 0xf4,                          // [19, 22] cancelled shares
  };
  Message msg = parse_message(bytes.data(), 23);
  ASSERT_TRUE(std::holds_alternative<CancelOrder>(msg));
  EXPECT_EQ(std::get<CancelOrder>(msg), (CancelOrder{5228, 0, 14400063065748, 23411, 500}));
}

TEST(ParseMessage, CancelOrderWrongLength) {
  const std::vector<std::uint8_t> bytes{
      0x58,                                            // [0]      type 'X'
      0x14, 0x6c,                                      // [1, 2]   locate
      0x00, 0x00,                                      // [3, 4]   tracking
      0x0d, 0x18, 0xc6, 0xa4, 0xce, 0x94,              // [5, 10]  timestamp
      0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x5b, 0x73,  // [11, 18] order ref
      0x00, 0x00, 0x01, 0xf4,                          // [19, 22] cancelled shares
  };
  EXPECT_THROW(parse_message(bytes.data(), 22), std::invalid_argument);
}

TEST(ParseMessage, DeleteOrder) {
  const std::vector<std::uint8_t> bytes{
      0x44,                                            // [0]      type 'D'
      0x20, 0x7e,                                      // [1, 2]   locate
      0x00, 0x00,                                      // [3, 4]   tracking
      0x0d, 0x18, 0xc3, 0x99, 0xa2, 0xd9,              // [5, 10]  timestamp
      0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x03, 0xb8,  // [11, 18] order ref
  };
  Message msg = parse_message(bytes.data(), 19);
  ASSERT_TRUE(std::holds_alternative<DeleteOrder>(msg));
  EXPECT_EQ(std::get<DeleteOrder>(msg), (DeleteOrder{8318, 0, 14400012002009, 952}));
}

TEST(ParseMessage, DeleteOrderWrongLength) {
  const std::vector<std::uint8_t> bytes{
      0x44,                                            // [0]      type 'D'
      0x20, 0x7e,                                      // [1, 2]   locate
      0x00, 0x00,                                      // [3, 4]   tracking
      0x0d, 0x18, 0xc3, 0x99, 0xa2, 0xd9,              // [5, 10]  timestamp
      0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x03, 0xb8,  // [11, 18] order ref
  };
  EXPECT_THROW(parse_message(bytes.data(), 18), std::invalid_argument);
}

TEST(ParseMessage, ReplaceOrder) {
  const std::vector<std::uint8_t> bytes{
      0x55,                                            // [0]      type 'U'
      0x17, 0xc0,                                      // [1, 2]   locate
      0x00, 0x00,                                      // [3, 4]   tracking
      0x0d, 0x18, 0xc4, 0xe9, 0x3e, 0xb8,              // [5, 10]  timestamp
      0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x02, 0x93,  // [11, 18] old order ref
      0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x38, 0xe3,  // [19, 26] new order ref
      0x00, 0x00, 0x06, 0x40,                          // [27, 30] shares
      0x00, 0x05, 0xc2, 0x38,                          // [31, 34] price
  };
  Message msg = parse_message(bytes.data(), 35);
  ASSERT_TRUE(std::holds_alternative<ReplaceOrder>(msg));
  EXPECT_EQ(std::get<ReplaceOrder>(msg),
            (ReplaceOrder{6080, 0, 14400033996472, 659, 14563, 1600, 377400}));
}

TEST(ParseMessage, ReplaceOrderWrongLength) {
  const std::vector<std::uint8_t> bytes{
      0x55,                                            // [0]      type 'U'
      0x17, 0xc0,                                      // [1, 2]   locate
      0x00, 0x00,                                      // [3, 4]   tracking
      0x0d, 0x18, 0xc4, 0xe9, 0x3e, 0xb8,              // [5, 10]  timestamp
      0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x02, 0x93,  // [11, 18] old order ref
      0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x38, 0xe3,  // [19, 26] new order ref
      0x00, 0x00, 0x06, 0x40,                          // [27, 30] shares
      0x00, 0x05, 0xc2, 0x38,                          // [31, 34] price
  };
  EXPECT_THROW(parse_message(bytes.data(), 34), std::invalid_argument);
}

TEST(ParseMessage, StockDirectory) {
  // Message #2 of the 01302019 sample day: the first Stock Directory ('R').
  const std::vector<std::uint8_t> bytes{
      0x52,                                            // [0]      type 'R'
      0x00, 0x01,                                      // [1, 2]   locate = 1
      0x00, 0x00,                                      // [3, 4]   tracking = 0
      0x0a, 0x4a, 0x4c, 0xee, 0x55, 0x99,              // [5, 10]  timestamp = 11314234545561
      0x41, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20,  // [11, 18] stock "A       "
      0x4e,                                            // [19]     market category 'N'
      0x20,                                            // [20]     financial status ' '
      0x00, 0x00, 0x00, 0x64,                          // [21, 24] round lot size = 100
      0x4e,                                            // [25]     round lots only 'N'
      0x43,                                            // [26]     issue classification 'C'
      0x5a, 0x20,                                      // [27, 28] issue sub-type "Z " (2 bytes)
      0x50,                                            // [29]     authenticity 'P'
      0x4e,                                            // [30]     short sale threshold 'N'
      0x20,                                            // [31]     IPO flag ' '
      0x31,                                            // [32]     LULD reference price tier '1'
      0x4e,                                            // [33]     ETP flag 'N'
      0x00, 0x00, 0x00, 0x00,                          // [34, 37] ETP leverage factor = 0
      0x4e,                                            // [38]     inverse indicator 'N'
  };
  Message msg = parse_message(bytes.data(), 39);
  ASSERT_TRUE(std::holds_alternative<StockDirectory>(msg));
  EXPECT_EQ(std::get<StockDirectory>(msg), (StockDirectory{1, 0, 11314234545561, "A       "}));
}

TEST(ParseMessage, StockDirectoryWrongLength) {
  // Message #2 of the 01302019 sample day: the first Stock Directory ('R').
  const std::vector<std::uint8_t> bytes{
      0x52,                                            // [0]      type 'R'
      0x00, 0x01,                                      // [1, 2]   locate = 1
      0x00, 0x00,                                      // [3, 4]   tracking = 0
      0x0a, 0x4a, 0x4c, 0xee, 0x55, 0x99,              // [5, 10]  timestamp = 11314234545561
      0x41, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20,  // [11, 18] stock "A       "
      0x4e,                                            // [19]     market category 'N'
      0x20,                                            // [20]     financial status ' '
      0x00, 0x00, 0x00, 0x64,                          // [21, 24] round lot size = 100
      0x4e,                                            // [25]     round lots only 'N'
      0x43,                                            // [26]     issue classification 'C'
      0x5a, 0x20,                                      // [27, 28] issue sub-type "Z " (2 bytes)
      0x50,                                            // [29]     authenticity 'P'
      0x4e,                                            // [30]     short sale threshold 'N'
      0x20,                                            // [31]     IPO flag ' '
      0x31,                                            // [32]     LULD reference price tier '1'
      0x4e,                                            // [33]     ETP flag 'N'
      0x00, 0x00, 0x00, 0x00,                          // [34, 37] ETP leverage factor = 0
      0x4e,                                            // [38]     inverse indicator 'N'
  };
  EXPECT_THROW(parse_message(bytes.data(), 38), std::invalid_argument);
}

#include "orderbook/order.hpp"
#include <gtest/gtest.h>
#include <stdexcept>

TEST(OrderTest, ValidOrderStoresFields) {
  Order o{1, Side::Buy, 10, 2, 0};

  EXPECT_EQ(o.id(), 1u);
  EXPECT_EQ(o.side(), Side::Buy);
  EXPECT_EQ(o.price(), 10);
  EXPECT_EQ(o.original_qty(), 2);
  EXPECT_EQ(o.remaining_qty(), 2);
  EXPECT_EQ(o.time(), 0);
}

TEST(OrderTest, ZeroQuantityThrows) {
  EXPECT_THROW((Order{1, Side::Buy, 10, 0, 0}), std::invalid_argument);
}

TEST(OrderTest, NegativeQuantityThrows) {
  EXPECT_THROW((Order{1, Side::Buy, 10, -1, 0}), std::invalid_argument);
}

TEST(OrderTest, ZeroPriceThrows) {
  EXPECT_THROW((Order{1, Side::Buy, 0, 1, 0}), std::invalid_argument);
}

TEST(OrderTest, NegativePriceThrows) {
  EXPECT_THROW((Order{1, Side::Buy, -1, 1, 0}), std::invalid_argument);
}

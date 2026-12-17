#include <gtest/gtest.h>
#include "orderbook/order_book.hpp"

using namespace orderbook;

TEST(ReduceTest, ReduceCorrectAskQuantity) {
  OrderBook ob;
  ob.add(Order{1, Side::Sell, 12, 10, 1});

  EXPECT_TRUE(ob.reduce(1, 5));

  EXPECT_EQ(ob.remaining_qty(1), 5);
}

TEST(ReduceTest, ReduceCorrectBuyQuantity) {
  OrderBook ob;
  ob.add(Order{1, Side::Buy, 12, 10, 1});

  EXPECT_TRUE(ob.reduce(1, 5));

  EXPECT_EQ(ob.remaining_qty(1), 5);
}

TEST(ReduceTest, ReducePreserveOrderSell) {
  OrderBook ob;
  ob.add(Order{1, Side::Sell, 10, 10, 1});
  ob.add(Order{2, Side::Sell, 10, 10, 2});
  ob.add(Order{3, Side::Sell, 10, 10, 3});

  EXPECT_TRUE(ob.reduce(2, 5));

  EXPECT_EQ(ob.remaining_qty(2), 5);
  EXPECT_EQ(ob.next_to_fill(Side::Sell), 1u);

  EXPECT_TRUE(ob.cancel(1));

  EXPECT_EQ(ob.next_to_fill(Side::Sell), 2u);

  EXPECT_TRUE(ob.cancel(2));

  EXPECT_EQ(ob.next_to_fill(Side::Sell), 3u);

  EXPECT_TRUE(ob.cancel(3));

  EXPECT_FALSE(ob.next_to_fill(Side::Sell).has_value());
}

TEST(ReduceTest, ReducePreserveOrderBuy) {
  OrderBook ob;
  ob.add(Order{1, Side::Buy, 10, 10, 1});
  ob.add(Order{2, Side::Buy, 10, 10, 2});
  ob.add(Order{3, Side::Buy, 10, 10, 3});

  EXPECT_TRUE(ob.reduce(2, 5));

  EXPECT_EQ(ob.remaining_qty(2), 5);
  EXPECT_EQ(ob.next_to_fill(Side::Buy), 1u);

  EXPECT_TRUE(ob.cancel(1));

  EXPECT_EQ(ob.next_to_fill(Side::Buy), 2u);

  EXPECT_TRUE(ob.cancel(2));

  EXPECT_EQ(ob.next_to_fill(Side::Buy), 3u);

  EXPECT_TRUE(ob.cancel(3));

  EXPECT_FALSE(ob.next_to_fill(Side::Buy).has_value());
}

TEST(ReduceTest, ReduceToZero) {
  OrderBook ob;
  ob.add(Order{1, Side::Sell, 12, 10, 1});

  EXPECT_TRUE(ob.reduce(1, 0));
  EXPECT_FALSE(ob.next_to_fill(Side::Sell).has_value());
  EXPECT_FALSE(ob.best_ask().has_value());
  EXPECT_FALSE(ob.remaining_qty(1));
  EXPECT_FALSE(ob.cancel(1));
}

TEST(ReduceTest, ReduceEqualRemaining) {
  OrderBook ob;
  ob.add(Order{1, Side::Sell, 12, 10, 1});

  EXPECT_THROW(static_cast<void>(ob.reduce(1, 10)), std::invalid_argument);
  EXPECT_EQ(ob.next_to_fill(Side::Sell), 1u);
  EXPECT_EQ(ob.remaining_qty(1), 10);
  EXPECT_TRUE(ob.cancel(1));
}

TEST(ReduceTest, ReducePartlyFilledOrder) {
  OrderBook ob;
  ob.add(Order{1, Side::Sell, 10, 10, 1});
  ob.add(Order{2, Side::Buy, 12, 6, 2});

  EXPECT_TRUE(ob.reduce(1, 3));
  EXPECT_EQ(ob.remaining_qty(1), 3);
  EXPECT_THROW(static_cast<void>(ob.reduce(1, 6)), std::invalid_argument);
  EXPECT_EQ(ob.next_to_fill(Side::Sell), 1u);
  EXPECT_TRUE(ob.cancel(1));
}

TEST(ReduceTest, ReduceFrontOrder) {
  OrderBook ob;
  ob.add(Order{1, Side::Sell, 10, 10, 1});
  ob.add(Order{2, Side::Sell, 10, 6, 2});

  EXPECT_TRUE(ob.reduce(1, 3));
  EXPECT_EQ(ob.remaining_qty(1), 3);
  EXPECT_EQ(ob.next_to_fill(Side::Sell), 1u);
  EXPECT_TRUE(ob.cancel(1));
  EXPECT_EQ(ob.next_to_fill(Side::Sell), 2u);
  EXPECT_TRUE(ob.cancel(2));
  EXPECT_FALSE(ob.next_to_fill(Side::Sell).has_value());
}

TEST(ReduceTest, ReduceBeforeMatch) {
  OrderBook ob;
  ob.add(Order{1, Side::Sell, 10, 10, 1});
  EXPECT_TRUE(ob.reduce(1, 3));
  EXPECT_EQ(ob.remaining_qty(1), 3);
  ob.add(Order{2, Side::Buy, 12, 6, 2});

  EXPECT_FALSE(ob.next_to_fill(Side::Sell).has_value());
  EXPECT_EQ(ob.next_to_fill(Side::Buy), 2u);
  EXPECT_EQ(ob.remaining_qty(2), 3);
}

TEST(ReduceTest, NegativeQuantityThrows) {
  OrderBook ob;
  ob.add(Order{1, Side::Sell, 12, 10, 1});

  EXPECT_THROW(static_cast<void>(ob.reduce(1, -1)), std::invalid_argument);

  EXPECT_EQ(ob.next_to_fill(Side::Sell), 1u);
  EXPECT_EQ(ob.remaining_qty(1), 10);
}

TEST(ReduceTest, ReduceLargerThanRemaining) {
  OrderBook ob;
  ob.add(Order{1, Side::Sell, 12, 10, 1});

  EXPECT_THROW(static_cast<void>(ob.reduce(1, 12)), std::invalid_argument);

  EXPECT_EQ(ob.next_to_fill(Side::Sell), 1u);
  EXPECT_EQ(ob.remaining_qty(1), 10);
}

TEST(ReduceTest, ReduceUnknownID) {
  OrderBook ob;
  ob.add(Order{1, Side::Sell, 12, 10, 1});

  EXPECT_FALSE(ob.reduce(2, 0));

  EXPECT_EQ(ob.next_to_fill(Side::Sell), 1u);
  EXPECT_EQ(ob.remaining_qty(1), 10);
}

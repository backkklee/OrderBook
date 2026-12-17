#include <gtest/gtest.h>
#include "orderbook/order_book.hpp"

using namespace orderbook;

TEST(ReplaceTest, ReplaceCorrectAsk) {
  OrderBook ob;
  ob.add(Order{1, Side::Sell, 12, 10, 1});

  EXPECT_TRUE(ob.replace(1, Order{2, Side::Sell, 10, 9, 2}).has_value());

  EXPECT_FALSE(ob.cancel(1));

  EXPECT_EQ(ob.next_to_fill(Side::Sell), 2u);
  EXPECT_EQ(ob.remaining_qty(2), 9);
}

TEST(ReplaceTest, ReplaceCorrectBid) {
  OrderBook ob;
  ob.add(Order{1, Side::Buy, 12, 10, 1});

  EXPECT_TRUE(ob.replace(1, Order{2, Side::Buy, 10, 9, 2}).has_value());

  EXPECT_FALSE(ob.cancel(1));

  EXPECT_EQ(ob.next_to_fill(Side::Buy), 2u);
  EXPECT_EQ(ob.remaining_qty(2), 9);
}

TEST(ReplaceTest, ReplaceSamePriceSell) {
  OrderBook ob;
  ob.add(Order{1, Side::Sell, 10, 10, 1});
  ob.add(Order{2, Side::Sell, 10, 10, 2});
  ob.add(Order{3, Side::Sell, 10, 10, 3});

  EXPECT_TRUE(ob.replace(2, Order{4, Side::Sell, 10, 11, 4}).has_value());

  EXPECT_FALSE(ob.cancel(2));
  EXPECT_EQ(ob.next_to_fill(Side::Sell), 1u);

  EXPECT_TRUE(ob.cancel(1));

  EXPECT_EQ(ob.next_to_fill(Side::Sell), 3u);

  EXPECT_TRUE(ob.cancel(3));

  EXPECT_EQ(ob.next_to_fill(Side::Sell), 4u);

  EXPECT_TRUE(ob.cancel(4));

  EXPECT_FALSE(ob.next_to_fill(Side::Sell).has_value());
}

TEST(ReplaceTest, ReplaceSamePriceBuy) {
  OrderBook ob;
  ob.add(Order{1, Side::Buy, 10, 10, 1});
  ob.add(Order{2, Side::Buy, 10, 10, 2});
  ob.add(Order{3, Side::Buy, 10, 10, 3});

  EXPECT_TRUE(ob.replace(2, Order{4, Side::Buy, 10, 11, 4}).has_value());

  EXPECT_FALSE(ob.cancel(2));
  EXPECT_EQ(ob.next_to_fill(Side::Buy), 1u);

  EXPECT_TRUE(ob.cancel(1));

  EXPECT_EQ(ob.next_to_fill(Side::Buy), 3u);

  EXPECT_TRUE(ob.cancel(3));

  EXPECT_EQ(ob.next_to_fill(Side::Buy), 4u);

  EXPECT_TRUE(ob.cancel(4));

  EXPECT_FALSE(ob.next_to_fill(Side::Buy).has_value());
}

TEST(ReplaceTest, ReplaceDiffPriceSell) {
  OrderBook ob;
  ob.add(Order{1, Side::Sell, 12, 10, 1});
  ob.add(Order{2, Side::Sell, 10, 10, 2});
  ob.add(Order{3, Side::Sell, 11, 10, 3});

  EXPECT_TRUE(ob.replace(2, Order{4, Side::Sell, 11, 11, 4}).has_value());

  EXPECT_FALSE(ob.cancel(2));
  EXPECT_EQ(ob.next_to_fill(Side::Sell), 3u);

  EXPECT_TRUE(ob.cancel(3));

  EXPECT_EQ(ob.next_to_fill(Side::Sell), 4u);

  EXPECT_TRUE(ob.cancel(4));

  EXPECT_EQ(ob.next_to_fill(Side::Sell), 1u);

  EXPECT_TRUE(ob.cancel(1));

  EXPECT_FALSE(ob.next_to_fill(Side::Sell).has_value());
}

TEST(ReplaceTest, ReplaceDiffPriceBuy) {
  OrderBook ob;
  ob.add(Order{1, Side::Buy, 12, 10, 1});
  ob.add(Order{2, Side::Buy, 10, 10, 2});
  ob.add(Order{3, Side::Buy, 11, 10, 3});

  EXPECT_TRUE(ob.replace(2, Order{4, Side::Buy, 11, 11, 4}).has_value());

  EXPECT_FALSE(ob.cancel(2));
  EXPECT_EQ(ob.next_to_fill(Side::Buy), 1u);

  EXPECT_TRUE(ob.cancel(1));

  EXPECT_EQ(ob.next_to_fill(Side::Buy), 3u);

  EXPECT_TRUE(ob.cancel(3));

  EXPECT_EQ(ob.next_to_fill(Side::Buy), 4u);

  EXPECT_TRUE(ob.cancel(4));

  EXPECT_FALSE(ob.next_to_fill(Side::Buy).has_value());
}

TEST(ReplaceTest, ReplaceAfterMatch) {
  OrderBook ob;
  ob.add(Order{1, Side::Buy, 12, 5, 1});
  ob.add(Order{2, Side::Sell, 10, 10, 2});

  EXPECT_FALSE(ob.next_to_fill(Side::Buy).has_value());
  EXPECT_EQ(ob.next_to_fill(Side::Sell), 2u);
  EXPECT_EQ(ob.remaining_qty(2), 5);

  EXPECT_TRUE(ob.replace(2, Order{4, Side::Sell, 11, 5, 4}).has_value());

  EXPECT_FALSE(ob.cancel(2));
  EXPECT_EQ(ob.next_to_fill(Side::Sell), 4u);
  EXPECT_FALSE(ob.next_to_fill(Side::Buy).has_value());

  EXPECT_TRUE(ob.cancel(4));

  EXPECT_FALSE(ob.next_to_fill(Side::Sell).has_value());
}

TEST(ReplaceTest, ReplaceBeforeMatch) {
  OrderBook ob;
  ob.add(Order{1, Side::Buy, 12, 5, 1});
  ob.add(Order{2, Side::Sell, 13, 10, 2});

  auto t = ob.replace(2, Order{4, Side::Sell, 10, 10, 4});

  ASSERT_TRUE(t.has_value());
  ASSERT_EQ(t->size(), 1u);
  EXPECT_EQ((*t)[0], (Trade{1, 4, 12, 5, 4}));
  EXPECT_FALSE(ob.cancel(2));
  EXPECT_EQ(ob.next_to_fill(Side::Sell), 4u);
  EXPECT_FALSE(ob.next_to_fill(Side::Buy).has_value());

  EXPECT_TRUE(ob.cancel(4));

  EXPECT_FALSE(ob.next_to_fill(Side::Sell).has_value());
}

TEST(ReplaceTest, ReplaceFullyMatch) {
  OrderBook ob;
  ob.add(Order{1, Side::Buy, 12, 5, 1});
  ob.add(Order{2, Side::Sell, 13, 10, 2});

  auto t = ob.replace(2, Order{4, Side::Sell, 10, 5, 4});

  ASSERT_TRUE(t.has_value());
  ASSERT_EQ(t->size(), 1u);
  EXPECT_EQ((*t)[0], (Trade{1, 4, 12, 5, 4}));
  EXPECT_FALSE(ob.cancel(2));
  EXPECT_FALSE(ob.cancel(4));
  EXPECT_FALSE(ob.next_to_fill(Side::Sell).has_value());
  EXPECT_FALSE(ob.next_to_fill(Side::Buy).has_value());
}

TEST(ReplaceTest, UnknownId) {
  OrderBook ob;
  ob.add(Order{1, Side::Sell, 12, 10, 1});

  EXPECT_FALSE(ob.replace(2, Order{3, Side::Sell, 10, 9, 2}).has_value());

  EXPECT_EQ(ob.next_to_fill(Side::Sell), 1u);
  EXPECT_EQ(ob.remaining_qty(1), 10);

  EXPECT_NO_THROW(ob.add(Order{3, Side::Sell, 10, 9, 2}));

  EXPECT_EQ(ob.next_to_fill(Side::Sell), 3u);

  EXPECT_TRUE(ob.cancel(3));

  EXPECT_EQ(ob.next_to_fill(Side::Sell), 1u);

  EXPECT_TRUE(ob.cancel(1));
}

TEST(ReplaceTest, ReplaceOrderZeroId) {
  OrderBook ob;
  ob.add(Order{1, Side::Sell, 12, 10, 1});

  EXPECT_THROW(static_cast<void>(ob.replace(1, Order{0, Side::Sell, 10, 9, 2})),
               std::invalid_argument);

  EXPECT_EQ(ob.next_to_fill(Side::Sell), 1u);
  EXPECT_EQ(ob.remaining_qty(1), 10);
  EXPECT_TRUE(ob.cancel(1));
}

TEST(ReplaceTest, ReplaceOrderWrongSide) {
  OrderBook ob;
  ob.add(Order{1, Side::Sell, 12, 10, 1});

  EXPECT_THROW(static_cast<void>(ob.replace(1, Order{2, Side::Buy, 10, 9, 2})),
               std::invalid_argument);

  EXPECT_EQ(ob.next_to_fill(Side::Sell), 1u);
  EXPECT_EQ(ob.remaining_qty(1), 10);
  EXPECT_TRUE(ob.cancel(1));
}

TEST(ReplaceTest, ReplaceOrderInvalidTime) {
  OrderBook ob;
  ob.add(Order{1, Side::Sell, 12, 10, 5});

  EXPECT_THROW(static_cast<void>(ob.replace(1, Order{2, Side::Sell, 10, 9, 3})),
               std::invalid_argument);

  EXPECT_EQ(ob.next_to_fill(Side::Sell), 1u);
  EXPECT_EQ(ob.remaining_qty(1), 10);
  EXPECT_TRUE(ob.cancel(1));
}

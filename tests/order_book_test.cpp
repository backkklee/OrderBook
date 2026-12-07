#include "orderbook/order_book.hpp"
#include <gtest/gtest.h>

TEST(OrderBookTest, NoBestBidBestAsk) {
  OrderBook ob;
  EXPECT_FALSE(ob.best_bid().has_value());
  EXPECT_FALSE(ob.best_ask().has_value());
}

TEST(OrderBookTest, SingleBid) {
  OrderBook ob;
  ob.add(Order{1, Side::Buy, 10, 1, 0});

  EXPECT_EQ(ob.best_bid(), 10);
  EXPECT_FALSE(ob.best_ask().has_value());
}

TEST(OrderBookTest, SingleAsk) {
  OrderBook ob;
  ob.add(Order{2, Side::Sell, 11, 2, 1});

  EXPECT_EQ(ob.best_ask(), 11);
  EXPECT_FALSE(ob.best_bid().has_value());
}

TEST(OrderBookTest, BestBidHighestPrice) {
  OrderBook ob;
  ob.add(Order{1, Side::Buy, 10, 1, 0});
  ob.add(Order{2, Side::Buy, 12, 1, 1});
  ob.add(Order{3, Side::Buy, 11, 1, 2});

  EXPECT_EQ(ob.best_bid(), 12);
}

TEST(OrderBookTest, BestAskLowestPrice) {
  OrderBook ob;
  ob.add(Order{1, Side::Sell, 12, 2, 1});
  ob.add(Order{2, Side::Sell, 11, 2, 2});
  ob.add(Order{3, Side::Sell, 13, 2, 3});

  EXPECT_EQ(ob.best_ask(), 11);
}

TEST(OrderBookTest, NextFillEmpty) {
  OrderBook ob;

  EXPECT_FALSE(ob.best_bid().has_value());
  EXPECT_FALSE(ob.next_to_fill(Side::Buy).has_value());
  EXPECT_FALSE(ob.next_to_fill(Side::Sell).has_value());
}

TEST(OrderBookTest, NextFillSamePriceIsEarliest) {
  OrderBook ob;
  ob.add(Order{1, Side::Buy, 10, 1, 0});
  ob.add(Order{2, Side::Buy, 10, 1, 1});
  ob.add(Order{3, Side::Sell, 11, 1, 0});
  ob.add(Order{4, Side::Sell, 11, 1, 1});

  EXPECT_EQ(ob.best_bid(), 10);
  EXPECT_EQ(ob.best_ask(), 11);
  EXPECT_EQ(ob.next_to_fill(Side::Buy), 1u);
  EXPECT_EQ(ob.next_to_fill(Side::Sell), 3u);
}

TEST(OrderBookTest, NextFillBetterBid) {
  OrderBook ob;
  ob.add(Order{1, Side::Buy, 10, 1, 0});
  ob.add(Order{2, Side::Buy, 11, 1, 1});

  EXPECT_EQ(ob.best_bid(), 11);
  EXPECT_EQ(ob.next_to_fill(Side::Buy), 2u);
}

TEST(OrderBookTest, NextFillBetterAsk) {
  OrderBook ob;
  ob.add(Order{1, Side::Sell, 11, 1, 0});
  ob.add(Order{2, Side::Sell, 10, 1, 1});

  EXPECT_EQ(ob.best_ask(), 10);
  EXPECT_EQ(ob.next_to_fill(Side::Sell), 2u);
}

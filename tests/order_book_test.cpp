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

TEST(OrderBookTest, CrossingOrderRestsUntilMatching) {
  OrderBook ob;
  ob.add(Order{1, Side::Buy, 11, 1, 0});
  ob.add(Order{3, Side::Sell, 10, 2, 0});

  EXPECT_EQ(ob.best_bid(), 11);
  EXPECT_EQ(ob.best_ask(), 10);
}

TEST(OrderBookTest, DISABLED_FillOrder) {
  OrderBook ob;
  ob.add(Order{1, Side::Buy, 11, 1, 0});
  ob.add(Order{3, Side::Sell, 10, 2, 0});

  EXPECT_FALSE(ob.best_bid().has_value());
  EXPECT_EQ(ob.best_ask(), 10);
  EXPECT_FALSE(ob.next_to_fill(Side::Buy).has_value());
  EXPECT_EQ(ob.next_to_fill(Side::Sell), 3u);
}

TEST(OrderBookTest, CancelSingleBid) {
  OrderBook ob;
  ob.add(Order{1, Side::Buy, 10, 1, 0});
  EXPECT_TRUE(ob.cancel(1));

  EXPECT_FALSE(ob.best_bid().has_value());
}

TEST(OrderBookTest, CancelSingleAsk) {
  OrderBook ob;
  ob.add(Order{1, Side::Sell, 10, 1, 0});
  EXPECT_TRUE(ob.cancel(1));

  EXPECT_FALSE(ob.best_ask().has_value());
}

TEST(OrderBookTest, CancelSamePriceBid) {
  OrderBook ob;
  ob.add(Order{1, Side::Buy, 10, 1, 0});
  ob.add(Order{2, Side::Buy, 10, 1, 2});
  EXPECT_TRUE(ob.cancel(1));

  EXPECT_EQ(ob.next_to_fill(Side::Buy), 2u);
}

TEST(OrderBookTest, CancelSamePriceAsk) {
  OrderBook ob;
  ob.add(Order{1, Side::Sell, 10, 1, 0});
  ob.add(Order{2, Side::Sell, 10, 1, 2});
  EXPECT_TRUE(ob.cancel(1));

  EXPECT_EQ(ob.next_to_fill(Side::Sell), 2u);
}

TEST(OrderBookTest, CancelHigherPriceBid) {
  OrderBook ob;
  ob.add(Order{1, Side::Buy, 11, 1, 0});
  ob.add(Order{2, Side::Buy, 10, 1, 2});
  ob.add(Order{3, Side::Buy, 10, 1, 3});
  EXPECT_TRUE(ob.cancel(1));

  EXPECT_EQ(ob.best_bid(), 10);
  EXPECT_EQ(ob.next_to_fill(Side::Buy), 2u);
}

TEST(OrderBookTest, CancelLowerPriceAsk) {
  OrderBook ob;
  ob.add(Order{1, Side::Sell, 11, 1, 0});
  ob.add(Order{2, Side::Sell, 10, 1, 2});
  ob.add(Order{3, Side::Sell, 11, 1, 3});
  EXPECT_TRUE(ob.cancel(2));

  EXPECT_EQ(ob.best_ask(), 11);
  EXPECT_EQ(ob.next_to_fill(Side::Sell), 1u);
}

TEST(OrderBookTest, CancelMiddleKeepsTimePriority) {
  OrderBook ob;
  ob.add(Order{1, Side::Buy, 10, 1, 0});
  ob.add(Order{2, Side::Buy, 10, 1, 2});
  ob.add(Order{3, Side::Buy, 10, 1, 3});
  EXPECT_TRUE(ob.cancel(2));

  EXPECT_EQ(ob.next_to_fill(Side::Buy), 1u);

  EXPECT_TRUE(ob.cancel(1));

  EXPECT_EQ(ob.next_to_fill(Side::Buy), 3u);
}

TEST(OrderBookTest, CancelUnknownId) {
  OrderBook ob;
  ob.add(Order{1, Side::Buy, 10, 1, 0});
  EXPECT_FALSE(ob.cancel(2));
}

TEST(OrderBookTest, CancelIdTwice) {
  OrderBook ob;
  ob.add(Order{1, Side::Buy, 10, 1, 0});
  EXPECT_TRUE(ob.cancel(1));
  EXPECT_FALSE(ob.cancel(1));
}

TEST(OrderBookTest, AddCanceledID) {
  OrderBook ob;
  ob.add(Order{1, Side::Buy, 10, 1, 0});
  EXPECT_EQ(ob.best_bid(), 10);
  EXPECT_TRUE(ob.cancel(1));
  ob.add(Order{1, Side::Sell, 11, 1, 1});
  EXPECT_EQ(ob.best_ask(), 11);
  EXPECT_TRUE(ob.cancel(1));
}

TEST(OrderBookTest, AddDuplicateId) {
  OrderBook ob;
  ob.add(Order{1, Side::Buy, 10, 1, 0});
  EXPECT_THROW((ob.add(Order{1, Side::Sell, 11, 1, 1})), std::invalid_argument);

  EXPECT_EQ(ob.best_bid(), 10);
  EXPECT_EQ(ob.next_to_fill(Side::Buy), 1);
  EXPECT_FALSE(ob.best_ask().has_value());

  EXPECT_TRUE(ob.cancel(1));
  EXPECT_FALSE(ob.best_bid().has_value());
  EXPECT_FALSE(ob.next_to_fill(Side::Buy).has_value());
}

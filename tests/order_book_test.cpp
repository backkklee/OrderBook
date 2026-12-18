#include "orderbook/order_book.hpp"
#include <gtest/gtest.h>

using namespace orderbook;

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
  ob.add(Order{3, Side::Sell, 11, 1, 2});
  ob.add(Order{4, Side::Sell, 11, 1, 3});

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
  EXPECT_THROW((ob.add(Order{1, Side::Sell, 11, 1, 1})), std::invalid_argument);
  EXPECT_FALSE(ob.best_bid().has_value());
  EXPECT_FALSE(ob.next_to_fill(Side::Buy).has_value());
}

TEST(OrderBookTest, AddDuplicateId) {
  OrderBook ob;
  ob.add(Order{1, Side::Buy, 10, 1, 0});
  EXPECT_THROW((ob.add(Order{1, Side::Sell, 11, 1, 1})), std::invalid_argument);

  EXPECT_EQ(ob.best_bid(), 10);
  EXPECT_EQ(ob.next_to_fill(Side::Buy), 1u);
  EXPECT_FALSE(ob.best_ask().has_value());

  EXPECT_TRUE(ob.cancel(1));
  EXPECT_FALSE(ob.best_bid().has_value());
  EXPECT_FALSE(ob.next_to_fill(Side::Buy).has_value());
}

TEST(OrderBookTest, AddUsedID) {
  OrderBook ob;
  ob.add(Order{10, Side::Buy, 10, 1, 0});
  EXPECT_THROW((ob.add(Order{2, Side::Sell, 11, 1, 1})), std::invalid_argument);

  EXPECT_EQ(ob.best_bid(), 10);
  EXPECT_EQ(ob.next_to_fill(Side::Buy), 10u);
  EXPECT_FALSE(ob.best_ask().has_value());

  EXPECT_TRUE(ob.cancel(10));
  EXPECT_FALSE(ob.best_bid().has_value());
  EXPECT_FALSE(ob.next_to_fill(Side::Buy).has_value());
}

TEST(OrderBookTest, AddZeroID) {
  OrderBook ob;
  EXPECT_THROW((ob.add(Order{0, Side::Sell, 11, 1, 1})), std::invalid_argument);
  EXPECT_FALSE(ob.best_ask().has_value());
  EXPECT_FALSE(ob.best_bid().has_value());
  EXPECT_FALSE(ob.next_to_fill(Side::Buy).has_value());
  EXPECT_FALSE(ob.next_to_fill(Side::Sell).has_value());
}

TEST(OrderBookTest, AddFilledID) {
  OrderBook ob;
  ob.add(Order{10, Side::Buy, 10, 1, 0});

  EXPECT_EQ(ob.best_bid(), 10);
  EXPECT_EQ(ob.next_to_fill(Side::Buy), 10u);
  EXPECT_FALSE(ob.best_ask().has_value());

  ob.add(Order{11, Side::Sell, 10, 1, 1});

  EXPECT_FALSE(ob.best_bid().has_value());
  EXPECT_FALSE(ob.next_to_fill(Side::Buy).has_value());

  EXPECT_THROW((ob.add(Order{11, Side::Sell, 11, 1, 1})), std::invalid_argument);
  EXPECT_FALSE(ob.best_bid().has_value());
  EXPECT_FALSE(ob.next_to_fill(Side::Buy).has_value());
}

TEST(OrderBookTest, AddTimeBackward) {
  OrderBook ob;
  ob.add(Order{1, Side::Buy, 10, 1, 5});
  EXPECT_THROW((ob.add(Order{2, Side::Sell, 11, 1, 1})), std::invalid_argument);

  EXPECT_EQ(ob.best_bid(), 10);
  EXPECT_EQ(ob.next_to_fill(Side::Buy), 1u);
  EXPECT_FALSE(ob.best_ask().has_value());

  EXPECT_TRUE(ob.cancel(1));
  EXPECT_FALSE(ob.best_bid().has_value());
  EXPECT_FALSE(ob.next_to_fill(Side::Buy).has_value());
}

TEST(OrderBookTest, NonCrossOrder) {
  OrderBook ob;
  ob.add(Order{1, Side::Buy, 11, 1, 0});
  auto t = ob.add(Order{3, Side::Sell, 12, 3, 0});

  EXPECT_TRUE(t.empty());
  EXPECT_EQ(ob.best_bid(), 11);
  EXPECT_EQ(ob.best_ask(), 12);
  EXPECT_EQ(ob.next_to_fill(Side::Buy), 1u);
  EXPECT_EQ(ob.next_to_fill(Side::Sell), 3u);
}

TEST(OrderBookTest, EqualPriceMatch) {
  OrderBook ob;
  ob.add(Order{1, Side::Buy, 11, 1, 0});
  auto t = ob.add(Order{3, Side::Sell, 11, 3, 0});

  ASSERT_EQ(t.size(), 1u);
  EXPECT_EQ(t[0], (Trade{1, 3, 11, 1, 0}));
  EXPECT_FALSE(ob.best_bid().has_value());
  EXPECT_EQ(ob.best_ask(), 11);
  EXPECT_FALSE(ob.next_to_fill(Side::Buy).has_value());
  EXPECT_EQ(ob.next_to_fill(Side::Sell), 3u);
}

TEST(OrderBookTest, FillRestingBuyOrder) {
  OrderBook ob;
  ob.add(Order{1, Side::Buy, 11, 1, 1});
  ob.add(Order{2, Side::Buy, 12, 1, 2});
  auto t = ob.add(Order{3, Side::Sell, 10, 3, 3});

  ASSERT_EQ(t.size(), 2u);
  EXPECT_EQ(t[0], (Trade{2, 3, 12, 1, 3}));
  EXPECT_EQ(t[1], (Trade{1, 3, 11, 1, 3}));
  EXPECT_FALSE(ob.best_bid().has_value());
  EXPECT_EQ(ob.best_ask(), 10);
  EXPECT_FALSE(ob.next_to_fill(Side::Buy).has_value());
  EXPECT_EQ(ob.next_to_fill(Side::Sell), 3u);
}

TEST(OrderBookTest, FillRestingSellOrder) {
  OrderBook ob;
  ob.add(Order{1, Side::Sell, 10, 2, 0});
  ob.add(Order{2, Side::Sell, 11, 2, 1});
  auto t = ob.add(Order{3, Side::Buy, 12, 5, 2});

  ASSERT_EQ(t.size(), 2u);
  EXPECT_EQ(t[0], (Trade{3, 1, 10, 2, 2}));
  EXPECT_EQ(t[1], (Trade{3, 2, 11, 2, 2}));
  EXPECT_FALSE(ob.best_ask().has_value());
  EXPECT_EQ(ob.best_bid(), 12);
  EXPECT_FALSE(ob.next_to_fill(Side::Sell).has_value());
  EXPECT_EQ(ob.next_to_fill(Side::Buy), 3u);
}

TEST(OrderBookTest, FillRestingMixOrder) {
  OrderBook ob;
  ob.add(Order{1, Side::Sell, 10, 2, 0});
  ob.add(Order{2, Side::Buy, 12, 5, 1});

  EXPECT_FALSE(ob.best_ask().has_value());
  EXPECT_EQ(ob.best_bid(), 12);
  EXPECT_FALSE(ob.next_to_fill(Side::Sell).has_value());
  EXPECT_EQ(ob.next_to_fill(Side::Buy), 2u);

  ob.add(Order{3, Side::Sell, 11, 2, 2});

  EXPECT_FALSE(ob.best_ask().has_value());
  EXPECT_EQ(ob.best_bid(), 12);
  EXPECT_FALSE(ob.next_to_fill(Side::Sell).has_value());
  EXPECT_EQ(ob.next_to_fill(Side::Buy), 2u);
}

TEST(OrderBookTest, FullFillRestingSellOrder) {
  OrderBook ob;
  ob.add(Order{1, Side::Sell, 10, 2, 0});
  ob.add(Order{3, Side::Buy, 12, 2, 2});

  EXPECT_FALSE(ob.best_ask().has_value());
  EXPECT_FALSE(ob.best_bid().has_value());
  EXPECT_FALSE(ob.next_to_fill(Side::Sell).has_value());
  EXPECT_FALSE(ob.next_to_fill(Side::Buy).has_value());
}

TEST(OrderBookTest, FullFillRestingBuyOrder) {
  OrderBook ob;
  ob.add(Order{1, Side::Buy, 12, 2, 0});
  ob.add(Order{2, Side::Sell, 10, 2, 2});

  EXPECT_FALSE(ob.best_ask().has_value());
  EXPECT_FALSE(ob.best_bid().has_value());
  EXPECT_FALSE(ob.next_to_fill(Side::Sell).has_value());
  EXPECT_FALSE(ob.next_to_fill(Side::Buy).has_value());
}

TEST(OrderBookTest, StopLimitSellOrder) {
  OrderBook ob;
  ob.add(Order{1, Side::Buy, 8, 2, 0});
  ob.add(Order{2, Side::Buy, 10, 2, 2});
  ob.add(Order{3, Side::Buy, 11, 2, 3});
  auto t = ob.add(Order{4, Side::Sell, 10, 5, 4});

  ASSERT_EQ(t.size(), 2u);
  EXPECT_EQ(t[0], (Trade{3, 4, 11, 2, 4}));
  EXPECT_EQ(t[1], (Trade{2, 4, 10, 2, 4}));
  EXPECT_EQ(ob.best_ask(), 10);
  EXPECT_EQ(ob.best_bid(), 8);
  EXPECT_EQ(ob.next_to_fill(Side::Sell), 4u);
  EXPECT_EQ(ob.next_to_fill(Side::Buy), 1u);
}

TEST(OrderBookTest, StopLimitBuyOrder) {
  OrderBook ob;
  ob.add(Order{1, Side::Sell, 12, 2, 0});
  ob.add(Order{2, Side::Sell, 10, 2, 2});
  ob.add(Order{3, Side::Sell, 11, 2, 3});
  auto t = ob.add(Order{4, Side::Buy, 11, 5, 4});

  ASSERT_EQ(t.size(), 2u);
  EXPECT_EQ(t[0], (Trade{4, 2, 10, 2, 4}));
  EXPECT_EQ(t[1], (Trade{4, 3, 11, 2, 4}));
  EXPECT_EQ(ob.best_ask(), 12);
  EXPECT_EQ(ob.best_bid(), 11);
  EXPECT_EQ(ob.next_to_fill(Side::Sell), 1u);
  EXPECT_EQ(ob.next_to_fill(Side::Buy), 4u);
}

TEST(OrderBookTest, TimePrioritySellOrder) {
  OrderBook ob;
  ob.add(Order{1, Side::Buy, 10, 2, 0});
  ob.add(Order{2, Side::Buy, 10, 2, 2});
  auto t = ob.add(Order{4, Side::Sell, 10, 2, 4});

  ASSERT_EQ(t.size(), 1u);
  EXPECT_EQ(t[0], (Trade{1, 4, 10, 2, 4}));
  EXPECT_FALSE(ob.best_ask().has_value());
  EXPECT_EQ(ob.best_bid(), 10);
  EXPECT_FALSE(ob.next_to_fill(Side::Sell).has_value());
  EXPECT_EQ(ob.next_to_fill(Side::Buy), 2u);
}

TEST(OrderBookTest, TimePriorityBuyOrder) {
  OrderBook ob;
  ob.add(Order{1, Side::Sell, 12, 2, 0});
  ob.add(Order{2, Side::Sell, 12, 2, 2});
  auto t = ob.add(Order{4, Side::Buy, 12, 2, 4});

  ASSERT_EQ(t.size(), 1u);
  EXPECT_EQ(t[0], (Trade{4, 1, 12, 2, 4}));
  EXPECT_EQ(ob.best_ask(), 12);
  EXPECT_FALSE(ob.best_bid().has_value());
  EXPECT_EQ(ob.next_to_fill(Side::Sell), 2u);
  EXPECT_FALSE(ob.next_to_fill(Side::Buy).has_value());
}

TEST(OrderBookTest, PartiallyFillRestingSellOrder) {
  OrderBook ob;
  ob.add(Order{1, Side::Sell, 10, 4, 0});
  ob.add(Order{3, Side::Buy, 12, 2, 2});

  EXPECT_EQ(ob.best_ask(), 10);
  EXPECT_FALSE(ob.best_bid().has_value());
  EXPECT_EQ(ob.next_to_fill(Side::Sell), 1u);
  EXPECT_FALSE(ob.next_to_fill(Side::Buy).has_value());

  ob.add(Order{4, Side::Buy, 12, 2, 2});
  EXPECT_FALSE(ob.best_ask().has_value());
  EXPECT_FALSE(ob.best_bid().has_value());
  EXPECT_FALSE(ob.next_to_fill(Side::Sell).has_value());
  EXPECT_FALSE(ob.next_to_fill(Side::Buy).has_value());
}

TEST(OrderBookTest, PartiallyFillRestingBuyOrder) {
  OrderBook ob;
  ob.add(Order{1, Side::Buy, 12, 4, 0});
  ob.add(Order{2, Side::Sell, 10, 2, 2});

  EXPECT_FALSE(ob.best_ask().has_value());
  EXPECT_EQ(ob.best_bid(), 12);
  EXPECT_FALSE(ob.next_to_fill(Side::Sell).has_value());
  EXPECT_EQ(ob.next_to_fill(Side::Buy), 1u);

  ob.add(Order{3, Side::Sell, 10, 2, 2});

  EXPECT_FALSE(ob.best_ask().has_value());
  EXPECT_FALSE(ob.best_bid().has_value());
  EXPECT_FALSE(ob.next_to_fill(Side::Sell).has_value());
  EXPECT_FALSE(ob.next_to_fill(Side::Buy).has_value());
}

TEST(OrderBookTest, CancelFullFillRestingOrder) {
  OrderBook ob;
  ob.add(Order{1, Side::Buy, 12, 2, 0});
  ob.add(Order{2, Side::Sell, 10, 2, 2});

  EXPECT_FALSE(ob.best_ask().has_value());
  EXPECT_FALSE(ob.best_bid().has_value());
  EXPECT_FALSE(ob.next_to_fill(Side::Sell).has_value());
  EXPECT_FALSE(ob.next_to_fill(Side::Buy).has_value());

  EXPECT_FALSE(ob.cancel(1));
  EXPECT_FALSE(ob.cancel(2));

  EXPECT_FALSE(ob.best_ask().has_value());
  EXPECT_FALSE(ob.best_bid().has_value());
  EXPECT_FALSE(ob.next_to_fill(Side::Sell).has_value());
  EXPECT_FALSE(ob.next_to_fill(Side::Buy).has_value());
}

TEST(OrderBookTest, CancelPartiallyFillRestingOrder) {
  OrderBook ob;
  ob.add(Order{1, Side::Buy, 12, 4, 0});
  ob.add(Order{2, Side::Sell, 10, 2, 2});

  EXPECT_FALSE(ob.best_ask().has_value());
  EXPECT_EQ(ob.best_bid(), 12);
  EXPECT_FALSE(ob.next_to_fill(Side::Sell).has_value());
  EXPECT_EQ(ob.next_to_fill(Side::Buy), 1u);

  EXPECT_TRUE(ob.cancel(1));

  EXPECT_FALSE(ob.best_ask().has_value());
  EXPECT_FALSE(ob.best_bid().has_value());
  EXPECT_FALSE(ob.next_to_fill(Side::Sell).has_value());
  EXPECT_FALSE(ob.next_to_fill(Side::Buy).has_value());
}

TEST(OrderBookTest, RemainingQtyAfterFilled) {
  OrderBook ob;
  ob.add(Order{1, Side::Sell, 10, 10, 1});
  ob.add(Order{2, Side::Buy, 12, 6, 2});

  EXPECT_EQ(ob.remaining_qty(1), 4);
}

TEST(OrderBookTest, RemainingQtyUnknownId) {
  OrderBook ob;
  ob.add(Order{1, Side::Sell, 10, 10, 1});

  EXPECT_FALSE(ob.remaining_qty(2).has_value());
}

TEST(OrderBookTest, SideOfSell) {
  OrderBook ob;
  ob.add(Order{1, Side::Sell, 10, 10, 1});

  EXPECT_EQ(ob.side_of(1), Side::Sell);
}

TEST(OrderBookTest, SideOfBuy) {
  OrderBook ob;
  ob.add(Order{1, Side::Buy, 10, 10, 1});

  EXPECT_EQ(ob.side_of(1), Side::Buy);
}

TEST(OrderBookTest, SideOfAfterCancel) {
  OrderBook ob;
  ob.add(Order{1, Side::Buy, 10, 10, 1});

  EXPECT_TRUE(ob.cancel(1));

  EXPECT_FALSE(ob.side_of(1).has_value());
}

TEST(OrderBookTest, SideOfUnknownId) {
  OrderBook ob;
  ob.add(Order{1, Side::Sell, 10, 10, 1});

  EXPECT_FALSE(ob.side_of(2).has_value());
}

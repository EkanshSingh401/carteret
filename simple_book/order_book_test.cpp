#include "order_book.hpp"

#include <gtest/gtest.h>

// A new book has no prices to report on either side.
TEST(OrderBook, EmptyBookHasNoPrices) {
    OrderBook book;
    EXPECT_FALSE(book.best_bid());
    EXPECT_FALSE(book.best_ask());
}

// Best prices and level totals have to follow every add, cancel and execute.
TEST(OrderBook, TracksBestPricesAndLevelTotals) {
    OrderBook book;
    EXPECT_TRUE(book.add(1, Side::Buy, 100, 10));
    EXPECT_TRUE(book.add(2, Side::Buy, 101, 5));
    EXPECT_TRUE(book.add(3, Side::Buy, 101, 7));
    EXPECT_TRUE(book.add(4, Side::Sell, 103, 4));
    EXPECT_TRUE(book.add(5, Side::Sell, 102, 6));
    EXPECT_EQ(book.best_bid(), (Level{101, 12}));
    EXPECT_EQ(book.best_ask(), (Level{102, 6}));

    EXPECT_TRUE(book.cancel(2));    // level shrinks
    EXPECT_EQ(book.best_bid(), (Level{101, 7}));
    EXPECT_TRUE(book.cancel(3));    // level disappears
    EXPECT_EQ(book.best_bid(), (Level{100, 10}));
    EXPECT_FALSE(book.cancel(3));    // already gone

    EXPECT_TRUE(book.execute(5, 2));    // partial fill
    EXPECT_EQ(book.best_ask(), (Level{102, 4}));
    EXPECT_FALSE(book.execute(5, 99));    // too many, no change
    EXPECT_EQ(book.best_ask(), (Level{102, 4}));
    EXPECT_TRUE(book.execute(5, 4));    // fully filled
    EXPECT_EQ(book.best_ask(), (Level{103, 4}));
    EXPECT_FALSE(book.cancel(5));
}

// The last two checks prove that none of the rejected calls changed the book.
TEST(OrderBook, RejectsBadInput) {
    OrderBook book;
    EXPECT_TRUE(book.add(1, Side::Buy, 100, 10));
    EXPECT_FALSE(book.add(1, Side::Sell, 200, 5));    // id in use
    EXPECT_FALSE(book.add(2, Side::Buy, 100, 0));     // zero quantity
    EXPECT_FALSE(book.execute(1, 0));
    EXPECT_FALSE(book.execute(9, 1));
    EXPECT_FALSE(book.modify(9, 100, 1));
    EXPECT_FALSE(book.modify(1, 100, 0));
    EXPECT_EQ(book.best_bid(), (Level{100, 10}));
    EXPECT_FALSE(book.best_ask());
}

// Modify can move an order to another level or resize it where it is.
TEST(OrderBook, ModifiesPriceAndQuantity) {
    OrderBook book;
    EXPECT_TRUE(book.add(1, Side::Sell, 50, 10));
    EXPECT_TRUE(book.add(2, Side::Sell, 51, 3));
    EXPECT_TRUE(book.modify(1, 52, 8));    // price moves away
    EXPECT_EQ(book.best_ask(), (Level{51, 3}));
    EXPECT_TRUE(book.modify(2, 51, 9));    // same price, new size
    EXPECT_EQ(book.best_ask(), (Level{51, 9}));
    EXPECT_TRUE(book.cancel(2));
    EXPECT_EQ(book.best_ask(), (Level{52, 8}));
    EXPECT_TRUE(book.cancel(1));
    EXPECT_FALSE(book.best_ask());
    EXPECT_TRUE(book.add(1, Side::Buy, 40, 1));    // id free again
    EXPECT_EQ(book.best_bid(), (Level{40, 1}));
}

// Two orders share a level, so each fill must come off the right one.
TEST(OrderBook, ExecutesOnBuySide) {
    OrderBook book;
    EXPECT_TRUE(book.add(1, Side::Buy, 100, 10));
    EXPECT_TRUE(book.add(2, Side::Buy, 100, 5));
    EXPECT_TRUE(book.execute(1, 4));
    EXPECT_EQ(book.best_bid(), (Level{100, 11}));
    EXPECT_TRUE(book.cancel(1));    // only 6 were left
    EXPECT_EQ(book.best_bid(), (Level{100, 5}));
    EXPECT_TRUE(book.execute(2, 5));
    EXPECT_FALSE(book.best_bid());
}

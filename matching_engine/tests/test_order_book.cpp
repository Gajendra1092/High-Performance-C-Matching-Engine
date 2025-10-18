#include "gtest/gtest.h"
#include "order_book.h"
#include "order.h"

class OrderBookTest : public ::testing::Test {
protected:
    void SetUp() override {
        book = std::make_unique<OrderBook>("BTC-USD");
        next_trade_id = 1;
    }

    std::unique_ptr<OrderBook> book;
    std::atomic<long long> next_trade_id;
};

TEST_F(OrderBookTest, AddSingleLimitOrder) {
    Order order{1, "BTC-USD", OrderType::LIMIT, OrderSide::BUY, 100.0, 10};
    book->add_order(order);

    auto snapshot = book->get_order_book_snapshot();
    ASSERT_EQ(snapshot.first.size(), 1);
    EXPECT_EQ(snapshot.first[0].price, 100.0);
    EXPECT_EQ(snapshot.first[0].quantity, 10);
    EXPECT_TRUE(snapshot.second.empty());
}

TEST_F(OrderBookTest, SimpleFullMatch) {
    // Add a resting sell order
    Order sell_order{1, "BTC-USD", OrderType::LIMIT, OrderSide::SELL, 101.0, 5};
    book->add_order(sell_order);

    // Incoming buy order that should match fully
    Order buy_order{2, "BTC-USD", OrderType::LIMIT, OrderSide::BUY, 101.0, 5};
    std::vector<Trade> trades = book->match_order(buy_order, next_trade_id);

    ASSERT_EQ(trades.size(), 1);
    EXPECT_EQ(trades[0].price, 101.0);
    EXPECT_EQ(trades[0].quantity, 5);
    EXPECT_EQ(trades[0].maker_order_id, 1);
    EXPECT_EQ(trades[0].taker_order_id, 2);

    // Book should be empty now
    auto snapshot = book->get_order_book_snapshot();
    EXPECT_TRUE(snapshot.first.empty());
    EXPECT_TRUE(snapshot.second.empty());
}

TEST_F(OrderBookTest, CancelOrder) {
    Order order{1, "BTC-USD", OrderType::LIMIT, OrderSide::BUY, 100.0, 10};
    book->add_order(order);

    auto snapshot1 = book->get_order_book_snapshot();
    ASSERT_EQ(snapshot1.first.size(), 1);

    book->cancel_order(1);

    auto snapshot2 = book->get_order_book_snapshot();
    EXPECT_TRUE(snapshot2.first.empty());
}

TEST_F(OrderBookTest, NoMatchDifferentPrices) {
    Order sell_order{1, "BTC-USD", OrderType::LIMIT, OrderSide::SELL, 102.0, 10};
    book->add_order(sell_order);

    Order buy_order{2, "BTC-USD", OrderType::LIMIT, OrderSide::BUY, 101.0, 10};
    std::vector<Trade> trades = book->match_order(buy_order, next_trade_id);

    EXPECT_TRUE(trades.empty());

    // Both orders should be on the book
    auto snapshot = book->get_order_book_snapshot();
    EXPECT_EQ(snapshot.first.size(), 1); // Bids
    EXPECT_EQ(snapshot.second.size(), 1); // Asks
}

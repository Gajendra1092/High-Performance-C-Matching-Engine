#include "order_book.h"
#include <iostream>

OrderBook::OrderBook(std::string symbol) : symbol_(symbol) {}

void OrderBook::add_order(Order& order) {
    if (order.type == OrderType::LIMIT) {
        add_limit_order(order);
    }
}

void OrderBook::cancel_order(long long order_id) {
    auto it = orders_by_id_.find(order_id);
    if (it == orders_by_id_.end()) {
        // Order not found
        return;
    }

    Order* order_to_cancel = it->second;
    order_to_cancel->quantity = 0; // Mark as cancelled

    // Remove from the book
    if (order_to_cancel->side == OrderSide::BUY) {
        auto& orders_at_price = bids_[order_to_cancel->price];
        orders_at_price.remove_if([order_id](const Order& o) { return o.order_id == order_id; });
        if (orders_at_price.empty()) {
            bids_.erase(order_to_cancel->price);
        }
    } else { // SELL
        auto& orders_at_price = asks_[order_to_cancel->price];
        orders_at_price.remove_if([order_id](const Order& o) { return o.order_id == order_id; });
        if (orders_at_price.empty()) {
            asks_.erase(order_to_cancel->price);
        }
    }

    orders_by_id_.erase(it);
}

std::vector<Trade> OrderBook::match_order(Order& order, long long& next_trade_id) {
    if (order.side == OrderSide::BUY) {
        return match(order, asks_, next_trade_id);
    } else {
        return match(order, bids_, next_trade_id);
    }
}

double OrderBook::get_best_bid() const {
    if (bids_.empty()) {
        return 0.0;
    }
    return bids_.begin()->first;
}

double OrderBook::get_best_ask() const {
    if (asks_.empty()) {
        return 0.0;
    }
    return asks_.begin()->first;
}

void OrderBook::add_limit_order(Order& order) {
    if (order.side == OrderSide::BUY) {
        bids_[order.price].push_back(order);
        orders_by_id_[order.order_id] = &bids_[order.price].back();
    } else {
        asks_[order.price].push_back(order);
        orders_by_id_[order.order_id] = &asks_[order.price].back();
    }
}

std::pair<std::vector<OrderBook::OrderBookLevel>, std::vector<OrderBook::OrderBookLevel>> OrderBook::get_order_book_snapshot() const {
    std::vector<OrderBookLevel> bids_snapshot;
    for (const auto& [price, orders] : bids_) {
        double quantity = 0;
        for (const auto& order : orders) {
            quantity += order.quantity;
        }
        bids_snapshot.push_back({price, quantity});
    }

    std::vector<OrderBookLevel> asks_snapshot;
    for (const auto& [price, orders] : asks_) {
        double quantity = 0;
        for (const auto& order : orders) {
            quantity += order.quantity;
        }
        asks_snapshot.push_back({price, quantity});
    }

    return {bids_snapshot, asks_snapshot};
}
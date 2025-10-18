#include "matching_engine.h"

MatchingEngine::MatchingEngine() : next_order_id_(1), next_trade_id_(1) {}

std::vector<Trade> MatchingEngine::add_order(Order& order) {
    // The global lock is removed from here.
    OrderBook* book = get_or_create_order_book(order.symbol);
    order.order_id = next_order_id_.fetch_add(1); // Use atomic fetch_add

    // The lock is now inside the OrderBook's match_order method.
    return book->match_order(order, next_trade_id_);
}

void MatchingEngine::cancel_order(long long order_id, const std::string& symbol) {
    // The global lock is removed from here.
    // Find without a lock.
    auto it = order_books_.find(symbol);
    if (it != order_books_.end()) {
        // The lock is now inside the OrderBook's cancel_order method.
        it->second->cancel_order(order_id);
    }
}

OrderBook* MatchingEngine::get_or_create_order_book(const std::string& symbol) {
    // First, check without a lock for performance.
    auto it = order_books_.find(symbol);
    if (it != order_books_.end()) {
        return it->second.get();
    }

    // If not found, acquire the engine lock to create it.
    std::lock_guard<std::mutex> lock(engine_mutex_);
    // Double-check in case another thread created it while we were waiting for the lock.
    it = order_books_.find(symbol);
    if (it == order_books_.end()) {
        auto book = std::make_unique<OrderBook>(symbol);
        it = order_books_.emplace(symbol, std::move(book)).first;
    }
    return it->second.get();
}

std::pair<std::vector<OrderBook::OrderBookLevel>, std::vector<OrderBook::OrderBookLevel>> MatchingEngine::get_order_book_snapshot(const std::string& symbol) {
    // The global lock is removed from here.
    OrderBook* book = get_or_create_order_book(symbol);
    // The lock is now inside the OrderBook's get_order_book_snapshot method.
    return book->get_order_book_snapshot();
}

#ifndef MATCHING_ENGINE_H
#define MATCHING_ENGINE_H

#include "order_book.h"
#include <string>
#include <vector>
#include <unordered_map>
#include <memory>
#include <mutex>
#include <atomic>

class MatchingEngine {
public:
    MatchingEngine();

    std::vector<Trade> add_order(Order& order);
    std::pair<std::vector<OrderBook::OrderBookLevel>, std::vector<OrderBook::OrderBookLevel>> get_order_book_snapshot(const std::string& symbol);
    void cancel_order(long long order_id, const std::string& symbol);

private:
    std::unordered_map<std::string, std::unique_ptr<OrderBook>> order_books_;
    std::atomic<long long> next_order_id_;
    std::atomic<long long> next_trade_id_;
    std::mutex engine_mutex_;

    OrderBook* get_or_create_order_book(const std::string& symbol);
};

#endif // MATCHING_ENGINE_H

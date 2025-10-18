
#ifndef ORDER_BOOK_H
#define ORDER_BOOK_H

#include "order.h"
#include "trade.h"
#include <map>
#include <list>
#include <string>
#include <vector>
#include <memory>
#include <unordered_map>
#include <iostream>
#include <mutex>
#include <atomic>

class OrderBook {
public:
    OrderBook(std::string symbol);

    void add_order(Order& order);
    void cancel_order(long long order_id);

    // Returns a vector of trades that occurred
    std::vector<Trade> match_order(Order& order, std::atomic<long long>& next_trade_id);

    struct OrderBookLevel {
        double price;
        double quantity;
    };

    std::pair<std::vector<OrderBookLevel>, std::vector<OrderBookLevel>> get_order_book_snapshot() const;
    double get_best_bid() const;
    double get_best_ask() const;

private:
    std::string symbol_;
    mutable std::mutex mutex_;

    // Bids: price -> list of orders (price descending)
    std::map<double, std::list<Order>, std::greater<double>> bids_;
    // Asks: price -> list of orders (price ascending)
    std::map<double, std::list<Order>> asks_;

    // For quick access to orders by ID for cancellation
    std::unordered_map<long long, Order*> orders_by_id_;

    void add_limit_order(Order& order);
    void remove_order(long long order_id, OrderSide side, double price);

    // Generic match function
    template<typename T>
    std::vector<Trade> match(Order& order, T& book, std::atomic<long long>& next_trade_id) {
        std::vector<Trade> trades;
        double remaining_quantity = order.quantity;

        if (order.type == OrderType::FOK) {
            double available_quantity = 0;
            for (auto const& [price_level, orders_at_level] : book) {
                bool price_compatible = (order.side == OrderSide::BUY && order.price >= price_level) ||
                                        (order.side == OrderSide::SELL && order.price <= price_level) ||
                                        order.type == OrderType::MARKET;
                if (!price_compatible) {
                    break;
                }
                for (auto const& resting_order : orders_at_level) {
                    available_quantity += resting_order.quantity;
                }
            }
            if (available_quantity < order.quantity) {
                order.quantity = 0; // Cancel the order
                return trades; // Return no trades
            }
        }


        for (auto it_level = book.begin(); it_level != book.end(); ) {
            if (remaining_quantity == 0) {
                break;
            }

            double price_level = it_level->first;
            auto& orders_at_level = it_level->second;

            bool price_compatible = (order.side == OrderSide::BUY && order.price >= price_level) ||
                                    (order.side == OrderSide::SELL && order.price <= price_level) ||
                                    order.type == OrderType::MARKET;

            if (!price_compatible) {
                break;
            }

            for (auto it_order = orders_at_level.begin(); it_order != orders_at_level.end();) {
                Order& resting_order = *it_order;
                double trade_quantity = std::min(remaining_quantity, resting_order.quantity);

                if (trade_quantity > 0) {
                    Trade new_trade = Trade{
                        next_trade_id.fetch_add(1),
                        this->symbol_,
                        price_level,
                        trade_quantity,
                        resting_order.order_id,
                        order.order_id,
                        order.side,
                        std::chrono::system_clock::now()
                    };
                    trades.push_back(new_trade);

                    remaining_quantity -= trade_quantity;
                    resting_order.quantity -= trade_quantity;
                }

                if (resting_order.quantity == 0) {
                    this->orders_by_id_.erase(resting_order.order_id);
                    it_order = orders_at_level.erase(it_order);
                } else {
                    ++it_order;
                }

                if (remaining_quantity == 0) {
                    break;
                }
            }

            if (orders_at_level.empty()) {
                it_level = book.erase(it_level);
            } else {
                ++it_level;
            }
        }

        order.quantity = remaining_quantity;

        // If there's any remaining quantity for a limit order, add it to the book
        if (remaining_quantity > 0 && order.type == OrderType::LIMIT) {
            this->add_limit_order(order);
        }

        return trades;
    }
};

#endif // ORDER_BOOK_H

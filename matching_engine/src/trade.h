
#ifndef TRADE_H
#define TRADE_H

#include <string>
#include <chrono>

struct Trade {
    long long trade_id;
    std::string symbol;
    double price;
    double quantity;
    long long maker_order_id;
    long long taker_order_id;
    OrderSide aggressor_side;
    std::chrono::time_point<std::chrono::system_clock> timestamp;
};

#endif // TRADE_H


#ifndef ORDER_H
#define ORDER_H

#include <string>
#include <chrono>

enum class OrderType {
    LIMIT,
    MARKET,
    IOC,
    FOK
};

enum class OrderSide {
    BUY,
    SELL
};

struct Order {
    long long order_id;
    std::string symbol;
    OrderType type;
    OrderSide side;
    double price;
    double quantity;
    std::chrono::time_point<std::chrono::system_clock> timestamp;
};

#endif // ORDER_H

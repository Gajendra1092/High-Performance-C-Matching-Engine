#include <iostream>
#include <thread>
#include <queue>
#include <mutex>
#include <vector>
#include <functional>
#include <chrono>
#include <fstream>
#include <sstream>
#include <iomanip>

#include "matching_engine.h"
#include "crow/crow_all.h"

// Helper to format a time_point as an ISO 8601 string
std::string time_point_to_string(const std::chrono::system_clock::time_point& tp) {
    auto in_time_t = std::chrono::system_clock::to_time_t(tp);
    
    std::stringstream ss;
    // Note: std::gmtime is not thread-safe. For a real-world high-performance system, a thread-safe alternative would be needed.
    ss << std::put_time(std::gmtime(&in_time_t), "%Y-%m-%dT%H:%M:%S");

    auto since_epoch = tp.time_since_epoch();
    auto s = std::chrono::duration_cast<std::chrono::seconds>(since_epoch);
    since_epoch -= s;
    auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(since_epoch);
    ss << '.' << std::setfill('0') << std::setw(3) << ms.count() << 'Z';

    return ss.str();
}

// A simple thread-safe queue
template<typename T>
class ThreadSafeQueue {
public:
    void push(T item) {
        std::lock_guard<std::mutex> lock(mtx_);
        queue_.push(std::move(item));
        cond_.notify_one();
    }

    T pop() {
        std::unique_lock<std::mutex> lock(mtx_);
        cond_.wait(lock, [this]{ return !queue_.empty(); });
        T item = std::move(queue_.front());
        queue_.pop();
        return item;
    }

private:
    std::queue<T> queue_;
    std::mutex mtx_;
    std::condition_variable cond_;
};

// Data to be broadcasted
struct BroadcastData {
    std::string symbol;
    std::vector<Trade> trades;
    std::pair<std::vector<OrderBook::OrderBookLevel>, std::vector<OrderBook::OrderBookLevel>> book_snapshot;
};

// Global variables for the broadcaster
ThreadSafeQueue<BroadcastData> broadcast_queue;
std::mutex ws_connections_mutex;
std::unordered_map<std::string, std::vector<crow::websocket::connection*>> book_ws_connections;
std::unordered_map<std::string, std::vector<crow::websocket::connection*>> trade_ws_connections;


// Broadcaster thread function
void broadcaster_thread() {
    while (true) {
        BroadcastData data = broadcast_queue.pop();

        // 1. Create JSON payloads once
        std::string trades_json_string;
        if (!data.trades.empty()) {
            crow::json::wvalue::list trades_json_broadcast;
            for (const auto& trade : data.trades) {
                trades_json_broadcast.push_back({{
                    {"timestamp", time_point_to_string(trade.timestamp)},
                    {"symbol", trade.symbol},
                    {"trade_id", trade.trade_id},
                    {"price", trade.price},
                    {"quantity", trade.quantity},
                    {"aggressor_side", (trade.aggressor_side == OrderSide::BUY ? "buy" : "sell")},
                    {"maker_order_id", trade.maker_order_id},
                    {"taker_order_id", trade.taker_order_id}
                }});
            }
            trades_json_string = crow::json::wvalue{trades_json_broadcast}.dump();
        }

        // Create Order Book JSON payload
        crow::json::wvalue::list bids_json_list;
        for (const auto& level : data.book_snapshot.first) {
            crow::json::wvalue::list bid_level;
            bid_level.push_back(level.price);
            bid_level.push_back(level.quantity);
            bids_json_list.push_back(std::move(bid_level));
        }

        crow::json::wvalue::list asks_json_list;
        for (const auto& level : data.book_snapshot.second) {
            crow::json::wvalue::list ask_level;
            ask_level.push_back(level.price);
            ask_level.push_back(level.quantity);
            asks_json_list.push_back(std::move(ask_level));
        }

        crow::json::wvalue book_json;
        book_json["timestamp"] = time_point_to_string(std::chrono::system_clock::now());
        book_json["symbol"] = data.symbol;
        book_json["bids"] = std::move(bids_json_list);
        book_json["asks"] = std::move(asks_json_list);
        std::string book_json_string = book_json.dump();

        // 2. Get copies of connections with a short lock
        std::vector<crow::websocket::connection*> trade_conns_copy;
        std::vector<crow::websocket::connection*> book_conns_copy;
        {
            std::lock_guard<std::mutex> _(ws_connections_mutex);
            if (trade_ws_connections.count(data.symbol)) {
                trade_conns_copy = trade_ws_connections[data.symbol];
            }
            if (book_ws_connections.count(data.symbol)) {
                book_conns_copy = book_ws_connections[data.symbol];
            }
        } // --- Lock is released here ---

        // 3. Broadcast outside the lock
        if (!trades_json_string.empty()) {
            for (auto* conn : trade_conns_copy) {
                conn->send_text(trades_json_string);
            }
        }
        for (auto* conn : book_conns_copy) {
            conn->send_text(book_json_string);
        }
    }
}


struct ConnectionData {
    std::string symbol;
};

int main() {
    // Start the background thread for broadcasting
    std::thread broadcaster(broadcaster_thread);
    broadcaster.detach();

    MatchingEngine engine;
    crow::SimpleApp app;

    CROW_ROUTE(app, "/health")
    ([]() {
        return "OK";
    });

    CROW_ROUTE(app, "/order").methods(crow::HTTPMethod::Post)
    ([&engine](const crow::request& req) {
        auto x = crow::json::load(req.body);
        if (!x) {
            return crow::response(400, "Invalid JSON");
        }

        Order order;
        try {
            order.symbol = x["symbol"].s();
            std::string order_type_str = x["order_type"].s();
            std::string side_str = x["side"].s();
            order.quantity = x["quantity"].d();
            order.price = x.count("price") ? x["price"].d() : 0.0;

            if (order_type_str == "market") order.type = OrderType::MARKET;
            else if (order_type_str == "limit") order.type = OrderType::LIMIT;
            else if (order_type_str == "ioc") order.type = OrderType::IOC;
            else if (order_type_str == "fok") order.type = OrderType::FOK;
            else return crow::response(400, "Invalid order_type");

            if (side_str == "buy") order.side = OrderSide::BUY;
            else if (side_str == "sell") order.side = OrderSide::SELL;
            else return crow::response(400, "Invalid side");

        } catch (const std::exception& e) {
            return crow::response(400, "Invalid order format");
        }
        
        // --- Fast Path ---
        std::vector<Trade> trades = engine.add_order(order);
        
        // --- Slow Path (Handled by background thread) ---
        auto book_snapshot = engine.get_order_book_snapshot(order.symbol);
        broadcast_queue.push({order.symbol, trades, book_snapshot});

        // --- Immediate Response ---
        crow::json::wvalue::list trades_json_resp;
        for (const auto& trade : trades) {
            trades_json_resp.push_back({{
                {"timestamp", time_point_to_string(trade.timestamp)},
                {"trade_id", trade.trade_id},
                {"symbol", trade.symbol},
                {"price", trade.price},
                {"quantity", trade.quantity},
                {"aggressor_side", (trade.aggressor_side == OrderSide::BUY ? "buy" : "sell")},
                {"maker_order_id", trade.maker_order_id},
                {"taker_order_id", trade.taker_order_id}
            }});
        }

        return crow::response(200, crow::json::wvalue{trades_json_resp});
    });

    CROW_ROUTE(app, "/book/<string>")
    ([&engine](const std::string& symbol) {
        auto snapshot = engine.get_order_book_snapshot(symbol);
        crow::json::wvalue::list bids_json;
        for (const auto& level : snapshot.first) {
            bids_json.push_back({{"price", level.price}, {"quantity", level.quantity}});
        }
        crow::json::wvalue::list asks_json;
        for (const auto& level : snapshot.second) {
            asks_json.push_back({{"price", level.price}, {"quantity", level.quantity}});
        }
        crow::json::wvalue book_json;
        book_json["bids"] = std::move(bids_json);
        book_json["asks"] = std::move(asks_json);
        return crow::response(book_json);
    });

    CROW_WEBSOCKET_ROUTE(app, "/ws/trades")
    .onaccept([&](const crow::request& req, void** userdata) {
        auto symbol = req.url_params.get("symbol");
        if (!symbol) return false;
        *userdata = new ConnectionData{symbol};
        return true;
    }) 
    .onopen([&](crow::websocket::connection& conn) {
        auto data = (ConnectionData*)conn.userdata();
        std::lock_guard<std::mutex> _(ws_connections_mutex);
        trade_ws_connections[data->symbol].push_back(&conn);
    })
    .onclose([&](crow::websocket::connection& conn, const std::string&, uint16_t) {
        auto data = (ConnectionData*)conn.userdata();
        std::lock_guard<std::mutex> _(ws_connections_mutex);
        auto& conns = trade_ws_connections[data->symbol];
        conns.erase(std::remove(conns.begin(), conns.end(), &conn), conns.end());
        delete data;
    });

    CROW_WEBSOCKET_ROUTE(app, "/ws/book")
    .onaccept([&](const crow::request& req, void** userdata) {
        auto symbol = req.url_params.get("symbol");
        if (!symbol) return false;
        *userdata = new ConnectionData{symbol};
        return true;
    })
    .onopen([&](crow::websocket::connection& conn) {
        auto data = (ConnectionData*)conn.userdata();
        std::lock_guard<std::mutex> _(ws_connections_mutex);
        book_ws_connections[data->symbol].push_back(&conn);
    })
    .onclose([&](crow::websocket::connection& conn, const std::string&, uint16_t) {
        auto data = (ConnectionData*)conn.userdata();
        std::lock_guard<std::mutex> _(ws_connections_mutex);
        auto& conns = book_ws_connections[data->symbol];
        conns.erase(std::remove(conns.begin(), conns.end(), &conn), conns.end());
        delete data;
    });

    CROW_ROUTE(app, "/")
    ([](const crow::request&, crow::response& res){
        std::ifstream in("web/ui/index.html", std::ios::in | std::ios::binary);
        if (in)
        {
            std::ostringstream contents;
            contents << in.rdbuf();
            in.close();
            res.set_header("Content-Type", "text/html");
            res.write(contents.str());
        }
        else
        {
            res.code = 500;
            res.write("Error: Could not open index.html. Make sure the executable is run from the project root directory.");
        }
        res.end();
    });
    
    app.port(18080).multithreaded().run();

    return 0;
}

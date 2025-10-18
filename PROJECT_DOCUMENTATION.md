# Quick Start Guide (For Running the Application)

This guide is for users who want to run the matching engine without building it from the source code.

## Prerequisites

- A Windows operating system.
- The project files, including the pre-compiled `engine.exe`.

## Running the Application

1.  **Locate the `engine.exe` file.** It should be in the `matching_engine/build_mingw/` directory.
2.  **Run the matching engine.** Double-click on `engine.exe` or run it from the command prompt:
    ```bash
    c:/Users/Gajendra/Desktop/Project/matching_engine/build_mingw/engine.exe
    ```
3.  **Keep the terminal window open.** The engine runs in this window.
4.  **Access the User Interface.** Open a web browser and go to the following address:
    [http://localhost:18080]

You should now see the trading interface and be able to place orders.

---

# Matching Engine Project Documentation

## Project Overview

This project implements a high-performance matching engine for a cryptocurrency trading platform, specifically handling orders for symbols like BTC-USD. It features:

- **Backend**: A C++-based matching engine using price-time priority for order matching.
- **Web Server**: Crow (C++ micro web framework) for REST API endpoints and WebSocket connections for real-time updates.
- **Frontend**: A simple HTML/JavaScript UI for placing orders, viewing recent trades, and displaying the order book with depth visualization.
- **Networking**: Integrates Boost.Asio (standalone version) for asynchronous I/O, though primarily used via Crow.
- **Testing**: Unit tests with Google Test for the order book functionality.
- **Load Testing**: Python script to simulate concurrent order submissions.
- **Build System**: CMake for cross-platform compilation (supports MinGW on Windows).

The engine supports limit, market, Immediate-or-Cancel (IOC), and Fill-or-Kill (FOK) order types for buy/sell sides. It maintains per-symbol order books, matches orders atomically, generates trades, and broadcasts updates via WebSockets.

Key goals: Low-latency order matching, thread-safety, and real-time data dissemination.

## Architecture

### High-Level Components

1. **MatchingEngine**: Central class managing multiple OrderBook instances (one per symbol). Handles order addition, cancellation, and snapshot retrieval. Uses atomic counters for IDs and a mutex for safe creation of new books.
   
2. **OrderBook**: Core data structure per symbol. Uses:
   - `std::map<double, std::list<Order>>` for bids (descending price) and asks (ascending price).
   - `std::unordered_map<long long, Order*>` for O(1) order lookup by ID.
   - Mutex for thread-safety during matching and updates.
   - Template-based matching logic for buy/sell symmetry.

3. **Web Server (Crow)**: 
   - REST API for order submission (`/order`), book snapshots (`/book/<symbol>`), and health check (`/health`).
   - WebSockets: `/ws/trades?symbol=<symbol>` for trade broadcasts, `/ws/book?symbol=<symbol>` for order book updates.
   - Serves static HTML UI at `/`.
   - Multithreaded on port 18080.

4. **Broadcaster**: Detached background thread using a thread-safe queue to broadcast JSON payloads (trades and book snapshots) to connected WebSocket clients. Minimizes lock contention by preparing JSON outside locks.

5. **Frontend UI**: Single-page app connecting to WebSockets for live updates. Includes order form (with validation), trades list (with flash animations), and order book tables with cumulative totals and depth bars.

6. **Data Structures**:
   - **Order**: Contains `order_id`, `symbol`, `type` (LIMIT/MARKET/IOC/FOK), `side` (BUY/SELL), `price`, `quantity`, `timestamp`.
   - **Trade**: Contains `trade_id`, `symbol`, `price`, `quantity`, `maker_order_id`, `taker_order_id`, `aggressor_side`, `timestamp`.

### Threading and Concurrency

- **Order Processing**: Fast path (matching) is lock-free where possible; locks are per-OrderBook to avoid global contention.
- **Broadcasting**: Separate thread pulls from a `ThreadSafeQueue<BroadcastData>` and sends to WebSocket connections (copies lists under short locks).
- **WebSockets**: Connection management with mutex-protected maps of symbol-to-connections.
- **UI Updates**: Client-side JavaScript handles real-time rendering without server polling.

### Data Flow

1. Client submits order via POST `/order` (JSON payload).
2. MatchingEngine assigns ID, routes to OrderBook.
3. OrderBook matches against opposite side (price-time priority), generates trades, adds remainder if applicable.
4. Response: Immediate JSON of executed trades.
5. Background: Queue book snapshot and trades for broadcast.
6. WebSockets push updates to subscribers.
7. UI: Form submission, live trades/book refresh.

## API Endpoints

### REST API

- **POST /order**
  - Payload: JSON with `symbol` (str), `order_type` (limit/market/ioc/fok), `side` (buy/sell), `quantity` (float, required), `price` (float, required for limit).
  - Response: 200 JSON array of trades (empty if no matches), or 400 for invalid input.
  - Example:
    ```json
    {
      "symbol": "BTC-USD",
      "order_type": "limit",
      "side": "buy",
      "quantity": 1.5,
      "price": 100.50
    }
    ```
    Trades format:
    ```json
    [
      {
        "timestamp": "2023-10-01T12:00:00.000Z",
        "trade_id": 1,
        "symbol": "BTC-USD",
        "price": 100.50,
        "quantity": 1.0,
        "aggressor_side": "buy",
        "maker_order_id": 123,
        "taker_order_id": 124
      }
    ]
    ```

- **GET /book/<symbol>**
  - Response: JSON with `bids` and `asks` arrays of `{price: float, quantity: float}`.
  - Example:
    ```json
    {
      "bids": [{"price": 100.0, "quantity": 10.0}],
      "asks": [{"price": 101.0, "quantity": 5.0}]
    }
    ```

- **GET /health**
  - Response: "OK" (plain text).

- **GET /** 
  - Serves `web/ui/index.html`.

### WebSocket Streams

- **ws://localhost:18080/ws/trades?symbol=<symbol>**
  - Messages: Array of trade JSON objects (same format as /order response).

- **ws://localhost:18080/ws/book?symbol=<symbol>**
  - Messages: JSON with `timestamp` (ISO string), `symbol`, `bids` (array of [price, quantity]), `asks` (array of [price, quantity]).
  - Example:
    ```json
    {
      "timestamp": "2023-10-01T12:00:00.000Z",
      "symbol": "BTC-USD",
      "bids": [[100.0, 10.0]],
      "asks": [[101.0, 5.0]]
    }
    ```

## Order Matching Logic

- **Price-Time Priority**: Matches at best price first, then FIFO within price level.
- **Limit Orders**: Match if incoming price crosses (buy >= ask or sell <= bid); remainder added to book.
- **Market Orders**: Match at any price until filled or book exhausted.
- **IOC**: Partial fills; unfilled portion discarded.
- **FOK**: All-or-nothing; rejected if cannot fully fill.
- **Trades**: Aggressor (taker) side recorded; price from resting (maker) order.
- **Cancellation**: By order_id; removes from book if found.

## Setup, Building, and Running

This guide provides detailed steps to set up the development environment, compile the project, and run the matching engine.

### 1. Prerequisites

Ensure you have the following software installed on your system:

- **CMake**: Version 3.10 or higher. You can download it from [cmake.org](https://cmake.org/download/).
- **C++17 Compiler**:
    - **Windows**: MinGW-w64 (GCC) or MSVC (Visual Studio 2017 or later).
    - **Linux**: GCC 7 or later, or Clang 5 or later.
- **Python**: Version 3.6 or higher, for running the load test script.

### 2. Environment Setup

Before building, you need to set up the required C++ libraries.

#### Asio

The project is configured to find the Asio library at `c:/Users/Gajendra/Desktop/Project/asio-1.36.0`.

- **Action**: Make sure the `asio-1.36.0` directory, containing the Asio headers, is present at the root of the project directory. The `CMakeLists.txt` file is already configured to look for it there.

#### Crow

The Crow web framework is a single-header library.

- **Action**: Download the `crow_all.h` file from the [Crow repository](https://github.com/CrowCpp/Crow). Place this file inside the `c:/Users/Gajendra/Desktop/Project/matching_engine/third_party/crow/` directory. Create the `crow` directory if it doesn't exist.

#### Google Test

The unit testing framework is handled automatically by CMake's `FetchContent` module. No manual download is required. It will be downloaded and configured during the build process.

### 3. Building the Project

The project uses CMake to generate build files for your specific compiler and platform.

1.  **Open a terminal or command prompt.**

2.  **Navigate to the `matching_engine` directory**:
    ```bash
    cd c:/Users/Gajendra/Desktop/Project/matching_engine
    ```

3.  **Create a build directory**: It's good practice to keep build files separate from source files.
    ```bash
    mkdir build
    cd build
    ```

4.  **Run CMake to generate build files**:
    - **For MinGW on Windows**:
      ```bash
      cmake .. -G "MinGW Makefiles"
      ```
    - **For Visual Studio on Windows**:
      ```bash
      cmake ..
      ```
    - **For Linux**:
      ```bash
      cmake ..
      ```
    This step will configure the project and download Google Test.

5.  **Compile the project**:
    ```bash
    cmake --build . --config Release
    ```
    This command will build two executables: `engine.exe` (the main application) and `run_tests.exe` (the unit tests).

### 4. Running the Engine

After a successful build, you can start the matching engine server.

1.  **The executable is located in the `build` directory.**
2.  **Run the engine**:
    ```bash
    ./engine.exe
    ```
3.  **Verification**: If successful, you will see the following output in your terminal, indicating that the server is running and listening on port 18080:
    ```
    Crow/0.1 server is running, post on http://localhost:18080
    ```

### 5. Accessing the User Interface

The project includes a web-based user interface to interact with the matching engine.

1.  **Open your web browser.**
2.  **Navigate to**: `http://localhost:18080`
3.  **The UI should load**, showing:
    - An order entry form.
    - An order book (Bids and Asks).
    - A list of recent trades.
    - Real-time updates are handled via WebSocket connections, so you should see the order book and trade list change as orders are placed and matched.

### 6. Running Tests

#### Unit Tests

The unit tests verify the core logic of the `OrderBook`.

1.  **The test executable is in the `build` directory.**
2.  **Run the tests**:
    ```bash
    ./run_tests.exe
    ```
    The output will show the results of the tests.

#### Load Test

A Python script is provided to simulate a high volume of orders.

1.  **Make sure the matching engine server is running.**
2.  **Open a new terminal.**
3.  **Navigate to the project root directory**:
    ```bash
    cd c:/Users/Gajendra/Desktop/Project
    ```
4.  **Run the script**:
    ```bash
    python load_test.py
    ```
    The script will send 10,000 orders and print performance statistics.

### Directory Structure

- `matching_engine/`
  - `src/`: Core C++ sources (main.cpp, matching_engine.*, order_book.*, order.h, trade.h).
  - `tests/`: GTest suite (test_order_book.cpp).
  - `third_party/crow/`: Crow framework.
  - `CMakeLists.txt`: Build config.
- `web/ui/`: Frontend (index.html).
- `load_test.py`: Performance tester.
- `asio-1.36.0/`: Standalone Boost.Asio library.

## Testing

- **Unit Tests**: Focus on OrderBook (add, match, cancel, snapshots). Run via `run_tests.exe`.
  - Examples: Single limit add, full match, cancellation, no-match on price mismatch.
- **Integration**: Use UI or curl for API; WebSockets via browser dev tools.
- **Load Testing**: `load_test.py` simulates 10k orders across 16 threads; reports RPS, latency.

## Limitations and Improvements

- **Thread-Safety**: Per-book locks; could shard further for scalability.
- **Persistence**: In-memory only; no order/trade storage.
- **Validation**: Basic JSON parsing; add schema validation.
- **Error Handling**: Simple; enhance with detailed errors.
- **Symbols**: Hardcoded BTC-USD in UI; make dynamic.
- **Security**: No auth; for demo only.
- **Performance**: Suitable for low-volume; optimize for HFT if needed (e.g., lock-free queues).

## Dependencies

- **Crow**: C++ web framework (third_party).
- **Boost.Asio**: Standalone (asio-1.36.0/include).
- **Google Test**: Fetched via CMake.
- **Frontend**: Vanilla JS, no external libs.

For contributions or issues, refer to the code structure above.
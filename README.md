# High-Performance C++ Matching Engine

This project is a high-performance, low-latency C++ matching engine for a financial trading platform. It uses a price-time priority algorithm to match buy and sell orders and supports various order types. The backend is built in C++ with the Crow micro-framework, providing a REST API for order submission and WebSockets for broadcasting real-time trade and order book updates. The project also includes a simple vanilla JavaScript frontend to visualize the order book, see live trades, and place orders.

## Key Features

- **High-Performance Engine**: C++ backend using a price-time priority algorithm for efficient order matching.
- **Real-Time Updates**: WebSocket integration to push live trade and order book data to the UI.
- **REST API**: A simple API for submitting orders and querying the order book.
- **Multiple Order Types**: Supports LIMIT, MARKET, Immediate-or-Cancel (IOC), and Fill-or-Kill (FOK) orders.
- **Web-Based UI**: A clean, functional frontend built with HTML and vanilla JavaScript to interact with the engine.
- **Robust Testing**: Includes unit tests with Google Test and a Python-based load testing script.
- **Cross-Platform Build**: Uses CMake for easy compilation on Windows and Linux.

## Architecture Overview

The system consists of a C++ backend server and an HTML/JS frontend.

1.  **Matching Engine**: The core C++ component that manages order books for different trading symbols. It is designed for thread-safety and low-latency matching.
2.  **Order Book**: Each symbol has its own order book that stores buy (bid) and sell (ask) orders in price-time priority.
3.  **Web Server (Crow)**: A C++ web server that exposes a REST API for order management and hosts WebSocket endpoints for real-time data streaming. It also serves the static frontend files.
4.  **Frontend UI**: A single-page application that connects to the backend via WebSockets to display live order books and trade history. Users can submit new orders through an intuitive form.

---

## Getting Started

There are two ways to get started: running the pre-compiled executable or building the project from the source.

### 1. Quick Start (For End-Users)

This method is for users who just want to run the application without compiling it.

#### Prerequisites
- A Windows operating system.
- The project files, including the pre-compiled `engine.exe`.

#### Running the Application
1.  **Locate the Executable**: Find `engine.exe` inside the `matching_engine/build_mingw/` directory.
2.  **Run the Engine**: Double-click `engine.exe` or run it from your terminal. A terminal window will open and show that the server is running.
    ```bash
    # From the project root directory
    ./matching_engine/build_mingw/engine.exe
    ```
3.  **Access the UI**: Open your web browser and navigate to **[http://localhost:18080](http://localhost:18080)**.

You should now see the trading interface and be able to interact with the engine.

### 2. Building from Source (For Developers)

This method is for developers who want to build, modify, or contribute to the project.

#### Prerequisites
- **CMake**: Version 3.10 or higher.
- **C++17 Compiler**:
    - **Windows**: MinGW-w64 (GCC) or MSVC (Visual Studio).
    - **Linux**: GCC 7+ or Clang 5+.
- **Python**: Version 3.6+ (for running the load test script).

#### Setup and Installation

1.  **Clone the Repository**:
    ```bash
    git clone <your-repository-url>
    cd <repository-name>
    ```

2.  **Set Up Dependencies**:
    - **Asio**: The project expects the Asio library to be in the `asio-1.36.0` directory at the project root. Ensure it is present.
    - **Crow**: Place the `crow_all.h` header file inside the `matching_engine/third_party/crow/` directory.
    - **Google Test**: This is handled automatically by CMake (`FetchContent`) and will be downloaded during the build process.

3.  **Build the Project**:
    - Create a build directory:
      ```bash
      cd matching_engine
      mkdir build
      cd build
      ```
    - Run CMake to generate build files.
      - **For MinGW on Windows**:
        ```bash
        cmake .. -G "MinGW Makefiles"
        ```
      - **For Visual Studio or Linux**:
        ```bash
        cmake ..
        ```
    - Compile the project:
      ```bash
      cmake --build . --config Release
      ```
      This will create two executables: `engine` (the main application) and `run_tests` (the test suite).

---

## Usage

### Running the Engine

After building, run the engine from the `matching_engine/build/` directory:
```bash
./engine
```
You should see a confirmation that the server is running on port 18080.

### Accessing the UI

1.  Open your web browser.
2.  Navigate to **[http://localhost:18080](http://localhost:18080)**.
3.  The UI will load, showing the order form, order book, and recent trades list.

---

## API Endpoints

### REST API

- `POST /order`: Submits a new order.
  - **Payload**: `{ "symbol": "BTC-USD", "order_type": "limit", "side": "buy", "quantity": 1.5, "price": 60000.0 }`
- `GET /book/<symbol>`: Retrieves a snapshot of the order book for a given symbol.
- `GET /health`: Health check endpoint. Returns "OK".

### WebSocket Streams

- `ws://localhost:18080/ws/trades?symbol=<symbol>`: Streams live trades for the specified symbol.
- `ws://localhost:18080/ws/book?symbol=<symbol>`: Streams live order book updates for the specified symbol.

---

## Running Tests

### Unit Tests

The unit tests verify the core logic of the `OrderBook`. From the `matching_engine/build/` directory, run:
```bash
./run_tests
```

### Load Test

A Python script is provided to simulate a high volume of orders.
1.  Make sure the matching engine server is running.
2.  From the project root directory, run:
    ```bash
    python load_test.py
    ```

---

## Directory Structure

```
.
├── asio-1.36.0/      # Asio library headers
├── matching_engine/
│   ├── src/          # Core C++ source files
│   ├── tests/        # Google Test unit tests
│   ├── third_party/  # External libraries (Crow)
│   ├── build/        # (Generated) Build output
│   └── CMakeLists.txt# Main build script
├── web/
│   └── ui/
│       └── index.html  # Frontend UI
├── load_test.py      # Python load testing script
└── README.md         # This file
```

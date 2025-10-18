import requests
import threading
import time
import random

# --- Configuration ---
URL = "http://localhost:18080/order"
NUM_REQUESTS = 10000  # Total number of orders to send
NUM_THREADS = 16      # Number of concurrent threads to simulate users

# --- Globals for storing results ---
results = {
    'successful_requests': 0,
    'failed_requests': 0,
    'latencies': []
}
results_lock = threading.Lock()

def generate_random_order():
    """Creates a random limit order payload."""
    side = random.choice(['buy', 'sell'])
    # Generate prices around a central point to encourage matching
    if side == 'buy':
        price = round(random.uniform(99.0, 100.9), 2)
    else:
        price = round(random.uniform(101.0, 102.9), 2)
    
    return {
        "symbol": "BTC-USD",
        "order_type": "limit",
        "side": side,
        "quantity": round(random.uniform(0.1, 1.0), 3),
        "price": price
    }

def worker(requests_per_thread):
    """The function for each thread to run."""
    session = requests.Session()
    for _ in range(requests_per_thread):
        order_payload = generate_random_order()
        start_time = time.perf_counter()
        try:
            response = session.post(URL, json=order_payload, timeout=5)
            latency = time.perf_counter() - start_time
            
            with results_lock:
                results['latencies'].append(latency)
                if response.status_code == 200:
                    results['successful_requests'] += 1
                else:
                    results['failed_requests'] += 1

        except requests.exceptions.RequestException:
            with results_lock:
                results['failed_requests'] += 1

def main():
    """Main function to set up and run the load test."""
    print(f"Starting load test with {NUM_REQUESTS} requests across {NUM_THREADS} threads...")
    
    # Ensure the engine is running
    try:
        requests.get("http://localhost:18080/health", timeout=2)
    except requests.exceptions.RequestException:
        print("\nERROR: Matching engine is not running at http://localhost:18080")
        print("Please start the engine first and then run this script.")
        return

    start_total_time = time.perf_counter()

    threads = []
    requests_per_thread = NUM_REQUESTS // NUM_THREADS
    for i in range(NUM_THREADS):
        thread = threading.Thread(target=worker, args=(requests_per_thread,))
        threads.append(thread)
        thread.start()

    for thread in threads:
        thread.join()

    total_time = time.perf_counter() - start_total_time

    # --- Print Results ---
    print("\n--- Load Test Results ---")
    print(f"Total Time:       {total_time:.2f} seconds")
    print(f"Total Requests:     {NUM_REQUESTS}")
    print(f"Successful:       {results['successful_requests']}")
    print(f"Failed:           {results['failed_requests']}")
    
    if results['successful_requests'] > 0:
        rps = results['successful_requests'] / total_time
        avg_latency = sum(results['latencies']) / len(results['latencies']) * 1000
        min_latency = min(results['latencies']) * 1000
        max_latency = max(results['latencies']) * 1000

        print(f"\nRequests Per Second (RPS): {rps:.2f}")
        print(f"Average Latency:  {avg_latency:.2f} ms")
        print(f"Min Latency:        {min_latency:.2f} ms")
        print(f"Max Latency:        {max_latency:.2f} ms")
    print("-------------------------")

if __name__ == "__main__":
    main()
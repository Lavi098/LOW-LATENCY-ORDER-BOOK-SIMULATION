# Low-Latency Order Book and Market Simulation Engine

Educational C++17 matching-engine prototype that simulates core exchange order-book behavior: price-time priority matching, resting bid/ask depth, order cancellation, replacement, execution, and high-throughput synthetic ingestion.

The project is designed as a trading-systems portfolio project for understanding market microstructure, order lifecycle handling, and latency-aware architecture.

## Features

- Price-time priority matching for limit orders
- Bid book sorted highest price first, ask book sorted lowest price first
- FIFO queueing inside each price level
- Add, cancel, replace, and execute order workflows
- Trade event generation for matched orders
- Custom memory pool for `Order` allocation
- Lock-free single-producer single-consumer ring buffer for ingestion
- Producer/consumer thread model separating synthetic feed generation from matching
- Mixed synthetic market-event benchmark with throughput and latency percentiles
- Assertion-based tests for matching, partial fills, cancels, replacement, execution, and multi-level sweeps

## Architecture

```text
Synthetic producer thread
        |
        v
SPSC ring buffer<IngestMessage*>
        |
        v
Consumer / matching thread
        |
        v
OrderBook
  - bids: highest price first
  - asks: lowest price first
  - index_: order id -> price, side, Order*
  - price levels: FIFO queues of resting orders
```

The current design intentionally keeps the `OrderBook` owned by one consumer thread. This serializes matching and avoids lock contention in the critical matching path.

## Benchmark

Latest local mixed-flow run:

```text
Processed 500000 mixed market events in 1674 milliseconds
Throughput: 298541 events/second
Flow: adds=350010 cancels=74919 success=74154 replaces=49876 success=49872 executes=25195 success=24916 trades=37854
Latency: avg=13009.82us p50=12909.65us p95=15681.70us p99=33527.00us max=67264.40us
```

The benchmark uses synthetic order flow, not real exchange data. Latency is measured end-to-end from message creation in the producer thread to completion of processing by the consumer thread, so it includes queueing delay and matching work.

## Build and Run

```bash
cmake -S . -B build
cmake --build build
./build/phase2_tests
./build/ingest_demo
```

## Current Synthetic Flow

The ingest demo generates approximately:

- 70% add events
- 15% cancel events
- 10% replace events
- 5% execute events

A small part of add flow is intentionally aggressive so the benchmark also exercises matching and trade generation.

## Key Files

- `include/order.hpp`: order types, IDs, side, order type, price, quantity
- `include/price_level.hpp`: FIFO queue of orders at a single price level
- `include/order_book.hpp`: public order book API
- `src/order_book.cpp`: matching, cancel, replace, execute implementation
- `include/mempool.hpp`: generic fixed-size memory pool
- `include/order_pool.hpp`: global `Order` pool
- `include/spsc_ring.hpp`: lock-free SPSC queue
- `src/ingest.cpp`: mixed synthetic feed and benchmark runner
- `tests/phase2_tests.cpp`: correctness tests

## Limitations and Future Work

- Cancel/replace currently scan within a price level; a production-style book would store per-order iterators for faster removal.
- Thread affinity is not implemented yet.
- `index_` is single-thread-owned, not a concurrent hash map.
- CSV/ITCH replay and real market data parsers are future extensions.
- Benchmark results depend on hardware, compiler, build flags, and system load.

## Resume Summary

Built a C++17 exchange-style matching engine implementing price-time priority, add/cancel/replace/execute order workflows, custom memory pooling, and lock-free SPSC ingestion. Benchmarked mixed synthetic market flow with throughput and p50/p99 latency metrics.

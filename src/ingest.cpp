#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <iomanip>
#include <iostream>
#include <random>
#include <string>
#include <thread>
#include <unordered_map>
#include <vector>

#include "order_book.hpp"
#include "order.hpp"
#include "spsc_ring.hpp"

using namespace orderbook;

namespace {

enum class MessageType { Add, Cancel, Replace, Execute };

struct IngestMessage {
    MessageType type{MessageType::Add};
    Order order{};
    OrderId target_id{0};
    Price new_price{0};
    Quantity new_qty{0};
    Quantity execute_qty{0};
    std::uint64_t created_ns{0};
};

struct Counters {
    std::uint64_t adds{0};
    std::uint64_t cancels{0};
    std::uint64_t replaces{0};
    std::uint64_t executes{0};
    std::uint64_t cancel_success{0};
    std::uint64_t replace_success{0};
    std::uint64_t execute_success{0};
    std::uint64_t trades{0};
};

struct LatencyStats {
    double avg_us{0.0};
    std::uint64_t p50_ns{0};
    std::uint64_t p95_ns{0};
    std::uint64_t p99_ns{0};
    std::uint64_t max_ns{0};
};

static SpscRing<IngestMessage*, 4096> ring;
static std::atomic<bool> stop_flag{false};

std::uint64_t now_ns() {
    return static_cast<std::uint64_t>(
        std::chrono::duration_cast<std::chrono::nanoseconds>(
            std::chrono::steady_clock::now().time_since_epoch())
            .count());
}

Side side_for_id(OrderId id) {
    return (id & 1U) == 0 ? Side::Sell : Side::Buy;
}

Price passive_price(Side side, std::mt19937_64& rng) {
    std::uniform_int_distribution<int> level(0, 999);
    if (side == Side::Buy) return static_cast<Price>(1 + level(rng));
    return static_cast<Price>(1001 + level(rng));
}

Price replacement_price(Side side, std::mt19937_64& rng) {
    std::uniform_int_distribution<int> level(0, 999);
    if (side == Side::Buy) return static_cast<Price>(1 + level(rng));
    return static_cast<Price>(1001 + level(rng));
}

Price aggressive_price(Side side, std::mt19937_64& rng) {
    std::uniform_int_distribution<int> level(0, 9);
    if (side == Side::Buy) return static_cast<Price>(1001 + level(rng));
    return static_cast<Price>(991 + level(rng));
}

void push_message(IngestMessage* msg) {
    while (!ring.try_push(msg)) {
        std::this_thread::yield();
    }
}

OrderId choose_live_id(const std::vector<OrderId>& live_ids, std::mt19937_64& rng) {
    std::uniform_int_distribution<std::size_t> pick(0, live_ids.size() - 1);
    return live_ids[pick(rng)];
}

void add_live_id(std::vector<OrderId>& live_ids,
                 std::unordered_map<OrderId, std::size_t>& live_pos,
                 OrderId id) {
    live_pos[id] = live_ids.size();
    live_ids.push_back(id);
}

void remove_live_id(std::vector<OrderId>& live_ids,
                    std::unordered_map<OrderId, std::size_t>& live_pos,
                    OrderId id) {
    auto pos_it = live_pos.find(id);
    if (pos_it == live_pos.end()) return;

    const std::size_t pos = pos_it->second;
    const OrderId back_id = live_ids.back();
    live_ids[pos] = back_id;
    live_pos[back_id] = pos;
    live_ids.pop_back();
    live_pos.erase(pos_it);
}

void producer_thread(std::uint64_t start_id, std::uint64_t count, std::uint32_t rate_us) {
    std::mt19937_64 rng(12345);
    std::uniform_int_distribution<int> event_pick(1, 100);
    std::uniform_int_distribution<int> add_style_pick(1, 100);
    std::uniform_int_distribution<int> qty_dist(1, 100);
    std::vector<OrderId> live_ids;
    std::unordered_map<OrderId, std::size_t> live_pos;
    live_ids.reserve(static_cast<std::size_t>(count / 2));
    live_pos.reserve(static_cast<std::size_t>(count / 2));

    OrderId next_id = start_id;
    for (std::uint64_t i = 0; i < count && !stop_flag.load(std::memory_order_relaxed); ++i) {
        const int event = event_pick(rng);
        auto* msg = new IngestMessage();
        msg->created_ns = now_ns();

        if (live_ids.empty() || event <= 70) {
            const OrderId id = next_id++;
            const Side side = side_for_id(id);
            const bool aggressive = !live_ids.empty() && add_style_pick(rng) <= 10;
            msg->type = MessageType::Add;
            msg->order = Order(id, msg->created_ns, side, OrderType::Limit,
                               aggressive ? aggressive_price(side, rng) : passive_price(side, rng),
                               static_cast<Quantity>(qty_dist(rng)));
            if (!aggressive) {
                add_live_id(live_ids, live_pos, id);
            }
        } else if (event <= 85) {
            const OrderId id = choose_live_id(live_ids, rng);
            msg->type = MessageType::Cancel;
            msg->target_id = id;
            remove_live_id(live_ids, live_pos, id);
        } else if (event <= 95) {
            const OrderId id = choose_live_id(live_ids, rng);
            const Side side = side_for_id(id);
            msg->type = MessageType::Replace;
            msg->target_id = id;
            msg->new_price = replacement_price(side, rng);
            msg->new_qty = static_cast<Quantity>(qty_dist(rng));
        } else {
            const OrderId id = choose_live_id(live_ids, rng);
            msg->type = MessageType::Execute;
            msg->target_id = id;
            msg->execute_qty = static_cast<Quantity>(qty_dist(rng));
            remove_live_id(live_ids, live_pos, id);
        }

        push_message(msg);

        if (rate_us > 0) {
            std::this_thread::sleep_for(std::chrono::microseconds(rate_us));
        }
    }

    stop_flag.store(true, std::memory_order_release);
}

LatencyStats summarize_latencies(std::vector<std::uint64_t>& latencies) {
    LatencyStats stats{};
    if (latencies.empty()) return stats;

    std::sort(latencies.begin(), latencies.end());
    unsigned long long total_ns = 0;
    for (std::uint64_t latency : latencies) {
        total_ns += latency;
    }

    const auto percentile = [&latencies](double p) {
        const auto idx = static_cast<std::size_t>((latencies.size() - 1) * p);
        return latencies[idx];
    };

    stats.avg_us = static_cast<double>(total_ns) / static_cast<double>(latencies.size()) / 1000.0;
    stats.p50_ns = percentile(0.50);
    stats.p95_ns = percentile(0.95);
    stats.p99_ns = percentile(0.99);
    stats.max_ns = latencies.back();
    return stats;
}

const char* side_name(Side side) {
    return side == Side::Buy ? "Buy" : "Sell";
}

void consumer_thread(OrderBook& book,
                     Counters& counters,
                     std::vector<std::uint64_t>& latencies) {
    while (!stop_flag.load(std::memory_order_acquire) || !ring.empty()) {
        IngestMessage* msg = nullptr;
        if (!ring.try_pop(msg)) {
            std::this_thread::yield();
            continue;
        }

        switch (msg->type) {
            case MessageType::Add: {
                ++counters.adds;
                const auto trades = book.onAdd(msg->order);
                counters.trades += trades.size();
                break;
            }
            case MessageType::Cancel:
                ++counters.cancels;
                if (book.onCancel(msg->target_id)) ++counters.cancel_success;
                break;
            case MessageType::Replace: {
                ++counters.replaces;
                const auto trades = book.onReplace(msg->target_id,
                                                   msg->new_price,
                                                   msg->new_qty,
                                                   now_ns());
                counters.trades += trades.size();
                if (!trades.empty() || book.totalAtPrice(msg->new_price, side_for_id(msg->target_id)) > 0) {
                    ++counters.replace_success;
                }
                break;
            }
            case MessageType::Execute:
                ++counters.executes;
                if (book.onExecute(msg->target_id, msg->execute_qty)) ++counters.execute_success;
                break;
        }

        latencies.push_back(now_ns() - msg->created_ns);
        delete msg;
    }
}

void print_book_snapshot(const OrderBook& book) {
    std::cout << "Final book snapshot:\n";
    if (book.bestBid().has_value()) {
        const Price p = *book.bestBid();
        std::cout << "Best Bid: " << p << " qty=" << book.totalAtPrice(p, Side::Buy) << "\n";
    } else {
        std::cout << "No bids\n";
    }

    if (book.bestAsk().has_value()) {
        const Price p = *book.bestAsk();
        std::cout << "Best Ask: " << p << " qty=" << book.totalAtPrice(p, Side::Sell) << "\n";
    } else {
        std::cout << "No asks\n";
    }
}

void print_side_depth(const OrderBook& book, Side side, Price from, Price to) {
    std::cout << side_name(side) << " depth:";
    for (Price p = from; p <= to; ++p) {
        const Quantity qty = book.totalAtPrice(p, side);
        if (qty > 0) std::cout << " " << p << "=" << qty;
    }
    std::cout << "\n";
}

} // namespace

int main() {
    OrderBook book;
    Counters counters;

    const std::uint64_t total_msgs = 1000000;
    const std::uint32_t rate_us = 0;
    std::vector<std::uint64_t> latencies;
    latencies.reserve(static_cast<std::size_t>(total_msgs));

    const auto start = std::chrono::steady_clock::now();
    std::thread prod(producer_thread, 1ull, total_msgs, rate_us);
    std::thread cons(consumer_thread, std::ref(book), std::ref(counters), std::ref(latencies));

    prod.join();
    cons.join();
    const auto end = std::chrono::steady_clock::now();

    const auto elapsed_ms = std::chrono::duration_cast<std::chrono::milliseconds>(end - start).count();
    const double elapsed_sec =
        static_cast<double>(std::chrono::duration_cast<std::chrono::microseconds>(end - start).count()) /
        1000000.0;
    const double throughput = elapsed_sec > 0.0 ? static_cast<double>(latencies.size()) / elapsed_sec : 0.0;
    LatencyStats latency_stats = summarize_latencies(latencies);

    std::cout << "Processed " << latencies.size() << " mixed market events in "
              << elapsed_ms << " milliseconds\n";
    std::cout << "Throughput: " << static_cast<std::uint64_t>(throughput)
              << " events/second\n";
    std::cout << "Flow: adds=" << counters.adds
              << " cancels=" << counters.cancels << " success=" << counters.cancel_success
              << " replaces=" << counters.replaces << " success=" << counters.replace_success
              << " executes=" << counters.executes << " success=" << counters.execute_success
              << " trades=" << counters.trades << "\n";
    std::cout << std::fixed << std::setprecision(2)
              << "Latency: avg=" << latency_stats.avg_us << "us"
              << " p50=" << static_cast<double>(latency_stats.p50_ns) / 1000.0 << "us"
              << " p95=" << static_cast<double>(latency_stats.p95_ns) / 1000.0 << "us"
              << " p99=" << static_cast<double>(latency_stats.p99_ns) / 1000.0 << "us"
              << " max=" << static_cast<double>(latency_stats.max_ns) / 1000.0 << "us\n";

    print_book_snapshot(book);
    print_side_depth(book, Side::Buy, 990, 1000);
    print_side_depth(book, Side::Sell, 1001, 1011);

    return 0;
}

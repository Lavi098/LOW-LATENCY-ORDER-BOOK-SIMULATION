#pragma once
#include "mempool.hpp"
#include "order.hpp"

namespace orderbook {
inline Mempool<Order, 10000000> orderPool(true); // 10M capacity, allow fallback
}
#include "order_book.hpp"
#include <limits>
#include <algorithm>
#include "order_pool.hpp"

namespace orderbook {

OrderBook::~OrderBook() {
    for (auto& kv : index_) {
        orderPool.deallocate(kv.second.ptr);
    }
    index_.clear();
    bids_.clear();
    asks_.clear();
}

static Order* allocate_order(const Order& o) {
    return orderPool.allocate(o);
}

std::optional<Price> OrderBook::bestBid() const noexcept {
    if (bids_.empty()) return std::nullopt;
    return bids_.begin()->first;
}

std::optional<Price> OrderBook::bestAsk() const noexcept {
    if (asks_.empty()) return std::nullopt;
    return asks_.begin()->first;
}

Quantity OrderBook::totalAtPrice(Price price, Side side) const noexcept {
    if (side == Side::Buy) {
        auto it = bids_.find(price);
        if (it == bids_.end()) return 0;
        return it->second.total_qty;
    }
    auto it = asks_.find(price);
    if (it == asks_.end()) return 0;
    return it->second.total_qty;
}

std::vector<TradeEvent> OrderBook::onAdd(const Order& incoming) {
    Order work = incoming;
    if (work.type == OrderType::Market) {
        if (work.side == Side::Buy) work.price = std::numeric_limits<Price>::max();
        else work.price = std::numeric_limits<Price>::min();
    }

    std::vector<TradeEvent> trades;
    if (work.side == Side::Buy) trades = matchBuy(work);
    else trades = matchSell(work);

    if (work.qty > 0) {
        Order* p = allocate_order(work);
        if (work.side == Side::Buy) {
            auto it = bids_.find(work.price);
            if (it == bids_.end()) it = bids_.emplace(work.price, PriceLevel(work.price)).first;
            it->second.push_back(p);
        } else {
            auto it = asks_.find(work.price);
            if (it == asks_.end()) it = asks_.emplace(work.price, PriceLevel(work.price)).first;
            it->second.push_back(p);
        }
        index_.emplace(p->id, Meta{work.price, work.side, p});
    }

    return trades;
}

std::vector<TradeEvent> OrderBook::matchBuy(Order& incoming) {
    std::vector<TradeEvent> trades;
    while (incoming.qty > 0) {
        auto bestAskOpt = bestAsk();
        if (!bestAskOpt) break;
        Price askP = *bestAskOpt;
        if (incoming.price < askP) break;

        auto it = asks_.begin();
        PriceLevel& lvl = it->second;
        while (incoming.qty > 0 && !lvl.empty()) {
            Order* resting = lvl.orders.front();
            Quantity tradeQty = std::min(incoming.qty, resting->qty);
            trades.push_back(TradeEvent{incoming.ts, lvl.price, tradeQty, incoming.id, resting->id});

            incoming.qty -= tradeQty;
            resting->qty -= tradeQty;
            lvl.total_qty -= tradeQty;

            if (resting->qty == 0) {
                lvl.pop_front();
                index_.erase(resting->id);
                orderPool.deallocate(resting);
            }
        }

        if (lvl.empty()) asks_.erase(it);
    }
    return trades;
}

std::vector<TradeEvent> OrderBook::matchSell(Order& incoming) {
    std::vector<TradeEvent> trades;
    while (incoming.qty > 0) {
        auto bestBidOpt = bestBid();
        if (!bestBidOpt) break;
        Price bidP = *bestBidOpt;
        if (incoming.price > bidP) break;

        auto it = bids_.begin();
        PriceLevel& lvl = it->second;
        while (incoming.qty > 0 && !lvl.empty()) {
            Order* resting = lvl.orders.front();
            Quantity tradeQty = std::min(incoming.qty, resting->qty);
            trades.push_back(TradeEvent{incoming.ts, lvl.price, tradeQty, incoming.id, resting->id});

            incoming.qty -= tradeQty;
            resting->qty -= tradeQty;
            lvl.total_qty -= tradeQty;

            if (resting->qty == 0) {
                lvl.pop_front();
                index_.erase(resting->id);
                orderPool.deallocate(resting);
            }
        }

        if (lvl.empty()) bids_.erase(it);
    }
    return trades;
}

bool OrderBook::onCancel(OrderId id) {
    auto it = index_.find(id);
    if (it == index_.end()) return false;
    Meta m = it->second;

    if (m.side == Side::Buy) {
        auto lvlIt = bids_.find(m.price);
        if (lvlIt != bids_.end() && lvlIt->second.remove(id)) {
            orderPool.deallocate(m.ptr);
            index_.erase(it);
            if (lvlIt->second.empty()) bids_.erase(lvlIt);
            return true;
        }
    } else {
        auto lvlIt = asks_.find(m.price);
        if (lvlIt != asks_.end() && lvlIt->second.remove(id)) {
            orderPool.deallocate(m.ptr);
            index_.erase(it);
            if (lvlIt->second.empty()) asks_.erase(lvlIt);
            return true;
        }
    }
    return false;
}

bool OrderBook::onExecute(OrderId id, Quantity qty) {
    auto it = index_.find(id);
    if (it == index_.end()) return false;
    Meta& m = it->second;
    Order* o = m.ptr;

    if (qty >= o->qty) {
        if (m.side == Side::Buy) {
            auto lvlIt = bids_.find(m.price);
            if (lvlIt != bids_.end()) lvlIt->second.remove(id);
            if (lvlIt != bids_.end() && lvlIt->second.empty()) bids_.erase(lvlIt);
        } else {
            auto lvlIt = asks_.find(m.price);
            if (lvlIt != asks_.end()) lvlIt->second.remove(id);
            if (lvlIt != asks_.end() && lvlIt->second.empty()) asks_.erase(lvlIt);
        }
        orderPool.deallocate(o);
        index_.erase(it);
    } else {
        o->qty -= qty;
        if (m.side == Side::Buy) {
            auto lvlIt = bids_.find(m.price);
            if (lvlIt != bids_.end()) lvlIt->second.total_qty -= qty;
        } else {
            auto lvlIt = asks_.find(m.price);
            if (lvlIt != asks_.end()) lvlIt->second.total_qty -= qty;
        }
    }
    return true;
}

std::vector<TradeEvent> OrderBook::onReplace(OrderId orig_id, Price new_price, Quantity new_qty, Timestamp now) {
    auto it = index_.find(orig_id);
    if (it == index_.end()) return {};
    Meta m = it->second;

    if (m.side == Side::Buy) {
        auto lvlIt = bids_.find(m.price);
        if (lvlIt != bids_.end()) lvlIt->second.remove(orig_id);
        if (lvlIt != bids_.end() && lvlIt->second.empty()) bids_.erase(lvlIt);
    } else {
        auto lvlIt = asks_.find(m.price);
        if (lvlIt != asks_.end()) lvlIt->second.remove(orig_id);
        if (lvlIt != asks_.end() && lvlIt->second.empty()) asks_.erase(lvlIt);
    }

    orderPool.deallocate(m.ptr);
    index_.erase(it);

    Order newOrder(orig_id, now, m.side, OrderType::Limit, new_price, new_qty);
    return onAdd(newOrder);
}

} // namespace orderbook
// tests/phase2_tests.cpp
#include "../include/order_book.hpp"
#include <iostream>
#include <cassert>

using namespace orderbook;

static void AddLimit_NoMatch() {
    OrderBook b;
    Order o1{1, 1, Side::Buy, OrderType::Limit, 1000, 50};
    auto trades = b.onAdd(o1);
    assert(trades.empty());
    auto best = b.bestBid();
    assert(best && *best == 1000);
    std::cout << "AddLimit_NoMatch OK\n";
}

static void AddLimit_MatchSingle() {
    OrderBook b;
    Order sell{2, 1, Side::Sell, OrderType::Limit, 1010, 100};
    b.onAdd(sell);
    Order buy{3, 2, Side::Buy, OrderType::Limit, 1020, 60};
    auto trades = b.onAdd(buy);
    assert(!trades.empty());
    assert(trades[0].qty == 60);
    // remaining at sell should be 40
    assert(b.totalAtPrice(1010, Side::Sell) == 40);
    std::cout << "AddLimit_MatchSingle OK\n";
}

static void PartialFill() {
    OrderBook b;
    Order sell{4,1,Side::Sell,OrderType::Limit,1050,100};
    b.onAdd(sell);
    Order buy{5,2,Side::Buy,OrderType::Limit,1060,30};
    auto trades = b.onAdd(buy);
    assert(trades.size()==1 && trades[0].qty==30);
    assert(b.totalAtPrice(1050, Side::Sell) == 70);
    std::cout << "PartialFill OK\n";
}

static void CancelOrder() {
    OrderBook b;
    Order o{6,1,Side::Buy,OrderType::Limit,2000,10};
    b.onAdd(o);
    bool removed = b.onCancel(6);
    assert(removed);
    assert(!b.bestBid().has_value());
    std::cout << "CancelOrder OK\n";
}

static void TimePriority() {
    OrderBook b;
    Order a{7,1,Side::Sell,OrderType::Limit,3000,50};
    Order c{8,2,Side::Sell,OrderType::Limit,3000,50};
    b.onAdd(a);
    b.onAdd(c);
    Order buy{9,3,Side::Buy,OrderType::Limit,3100,70};
    auto trades = b.onAdd(buy);
    // first fill from a (id 7) 50 then from c 20
    assert(trades.size()>=1);
    assert(trades[0].passive == 7);
    std::cout << "TimePriority OK\n";
}

static void ReplaceOrder() {
    OrderBook b;
    Order buy{10,1,Side::Buy,OrderType::Limit,1000,100};
    b.onAdd(buy);
    auto trades = b.onReplace(10, 1005, 80, 2);
    assert(trades.empty());
    assert(b.totalAtPrice(1000, Side::Buy) == 0);
    assert(b.totalAtPrice(1005, Side::Buy) == 80);
    std::cout << "ReplaceOrder OK\n";
}

static void ExecuteOrder() {
    OrderBook b;
    Order sell{11,1,Side::Sell,OrderType::Limit,1010,100};
    b.onAdd(sell);
    assert(b.onExecute(11, 40));
    assert(b.totalAtPrice(1010, Side::Sell) == 60);
    assert(b.onExecute(11, 60));
    assert(!b.bestAsk().has_value());
    std::cout << "ExecuteOrder OK\n";
}

static void MultiLevelSweep() {
    OrderBook b;
    b.onAdd(Order{12,1,Side::Sell,OrderType::Limit,1001,50});
    b.onAdd(Order{13,2,Side::Sell,OrderType::Limit,1002,50});
    b.onAdd(Order{14,3,Side::Sell,OrderType::Limit,1003,50});

    Order buy{15,4,Side::Buy,OrderType::Limit,1002,120};
    auto trades = b.onAdd(buy);
    assert(trades.size() == 2);
    assert(trades[0].price == 1001 && trades[0].qty == 50);
    assert(trades[1].price == 1002 && trades[1].qty == 50);
    assert(b.totalAtPrice(1003, Side::Sell) == 50);
    assert(b.totalAtPrice(1002, Side::Buy) == 20);
    std::cout << "MultiLevelSweep OK\n";
}

int main() {
    AddLimit_NoMatch();
    AddLimit_MatchSingle();
    PartialFill();
    CancelOrder();
    TimePriority();
    ReplaceOrder();
    ExecuteOrder();
    MultiLevelSweep();
    std::cout << "All Phase2 tests passed\n";
    return 0;
}

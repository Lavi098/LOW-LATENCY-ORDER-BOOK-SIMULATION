#pragma once

#include "order.hpp"
#include <deque>

namespace orderbook {

class PriceLevel {
public:
    using OrderPtr = Order*;

    explicit PriceLevel(Price p) noexcept : price(p), total_qty(0) {}

    Price price;
    std::deque<OrderPtr> orders;   
    //  why not directly store Order objects in the deque instead of pointers to Order objects  - storing pointers to Order objects in the deque allows us to manage the lifetime of the Order objects separately from the PriceLevel class this is important because orders may need to be accessed and modified from different parts of the code such as the order book and the index unordered map by using pointers we can ensure that there is a single instance of each Order object that can be shared and modified across different parts of the code without needing to worry about copying or moving Order objects which can be expensive in terms of performance especially if they contain a lot of data
    // storing poiter is cheap than copying the entire order object every time we need to add it to the price level or access it from the price level this can help improve performance and reduce memory usage in the order book implementation
    Quantity total_qty{0};

    void push_back(OrderPtr o) noexcept {
        orders.push_back(o);
        total_qty += o->qty;
    }

    OrderPtr pop_front() noexcept {
        if (orders.empty()) return nullptr;
        OrderPtr front = orders.front();
        total_qty -= front->qty;
        orders.pop_front();
        return front;
    }

    bool remove(OrderId id) noexcept {
        for (auto it = orders.begin(); it != orders.end(); ++it) {
            if ((*it)->id == id) {   // why *it not direct it->id  - since orders is a deque of pointers to Order objects, *it dereferences the iterator to get the actual Order pointer and then we can access the id member of the Order object using the -> operator if we were to use it->id directly it would be trying to access the id member of the iterator itself which does not exist and would result in a compilation error by using *it we correctly dereference the iterator to get the Order pointer and then access the id member of the Order object
                total_qty -= (*it)->qty;
                orders.erase(it);
                return true;
            }
        }
        return false;
    }

    bool empty() const noexcept { return orders.empty(); }
};
/*
What it is: the container for all orders at a single price (a small queue).
Plain purpose: imagine a line of people waiting at a cashier — this file implements that line for orders at the same price. It keeps them in arrival order and tracks the total amount available at that price.
Why we made it: matching follows price‑then‑time priority. Grouping same‑price orders into a simple FIFO queue makes it easy and efficient to fill the oldest orders first and to know how much sits at a price


*/


} // namespace orderbook

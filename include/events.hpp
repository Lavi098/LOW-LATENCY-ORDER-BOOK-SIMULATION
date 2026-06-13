# pragma once

#include <cstdint>
#include "order.hpp"  // include the order header file which contains the definition of the Order struct and related types

namespace orderbook
{
    
    struct TradeEvent
    {
        Timestamp ts;
        Price price;  //tickss
        Quantity qty;
        OrderId aggressor;   // id of incoming (aggressor) order
        OrderId passive;    // id of resting order matched
    };

    struct OrderEvent
    {
        enum class Type {Add , Execute , Cancel , Replace , Snapshot} type;
        Timestamp ts;
        OrderId order_id;  // id of the order associated with the event of add/replace
        Side side;
        Price price;
        Quantity qty;
        OrderId orig_order_id;  // reference order id for cancel/replace
    };

/*
What it is: tiny definitions for the messages the engine produces or consumes — e.g., a TradeEvent (a completed match) and a generic OrderEvent (add/cancel/execute/replace).
Plain purpose: it gives names and fields to the things we log and replay. When the engine matches two orders it emits a TradeEvent. When we read a feed we turn lines into OrderEvents.
Why we made it: separating events from order storage keeps I/O and logging independent from the internal book. It makes replay, testing and output easy and consistent.

*/

}
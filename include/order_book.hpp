#pragma once

#include <map>
#include <unordered_map>
#include <vector>
#include <memory>
#include <optional>
#include "order.hpp"  // include the order header file which contains the definition of the Order struct and related types
#include "price_level.hpp"  // include the price level header file which contains the definition of the PriceLevel class used for managing orders at each price level
#include "events.hpp"  // include the events header file which contains the definition of the TradeEvent and Order Event structs used for representing trade and order events in the order book

/*
What it is: the public interface and high‑level layout for the order book itself. It declares the main operations: add an order, cancel, replace, execute, and query best bid/ask.
Plain purpose: this is the engine’s API — the functions other parts (feed reader, tests, strategies) call to interact with the book. Internally it keeps two ordered lists of price levels (one for buys, one for sells) and an index to find orders by ID.
Why we made it: the order book coordinates matching, storing resting orders and producing trades. Keeping this logic behind a small, well‑documented API lets you change internals later (memory pool, lock‑free queues, etc.) without breaking the rest of the code.

*/

namespace orderbook // namespace is used to group related code together and avoid name conflits
{
    class OrderBook
    {
        public:
        OrderBook() = default;
        ~OrderBook();

        std::vector<TradeEvent> onAdd(const Order& incoming);  // const - i promise not to modify incoming order (compiler enforces  this ) , without refrence it would be a copy of the order object which can be expensive in terms of performance especially if the order object contains a lot of data by using const reference we can avoid unnecessary copying and improve performance while still ensuring that the original order object is not modified by the onAdd function

        bool onCancel(OrderId id);

        std::vector<TradeEvent> onReplace(OrderId orig_id  , Price new_price, Quantity new_qty, Timestamp now);

        bool onExecute(OrderId id  , Quantity qty);

        // Queries
        std::optional<Price> bestBid() const noexcept;  //optinal - this is a wrapper around the Price type that can represent either a valid price or the absence of a price this is useful for functions like bestBid and bestAsk which may not always have a valid price to return for example if the order book is empty there would be no best bid or best ask price available by using std::optional we can return std::nullopt to indicate that there is no valid price available instead of returning a default value like 0 which could be misinterpreted as a valid price this allows us to handle cases where there is no best bid or best ask price in a clear and consistent way
        // design principle used - expressive return type - by using std::optional<Price> as the return type for the bestBid and bestAsk functions we can clearly indicate that these functions may not always have a valid price to return this makes the code more expressive and easier to understand for users of the OrderBook class they can easily see that the return value may be empty and handle that case appropriately in their code this also helps to prevent bugs and improve the overall robustness of the code by providing a clear contract for what these functions can return
        // whywe use const here with noexcept  - const indicates that the function does not modify the state of the object and can be called on const instances of the class this is important for functions like bestBid and bestAsk which are meant to be read-only operations that do not change the order book state noexcept indicates that the function is guaranteed not to throw any exceptions this can help with performance optimizations and also provides a clear contract to users of the function that it will not throw exceptions allowing them to write safer code without needing to worry about exception handling in these cases
        std::optional<Price> bestAsk() const noexcept;

        //utility : currently total resting quantity at a given price level for a given side
        Quantity  totalAtPrice(Price price, Side side) const noexcept;


        private:

        std::vector<TradeEvent> matchBuy(Order& incoming);
        std::vector<TradeEvent> matchSell(Order& incoming);

        //Book Storage
        std::map<Price , PriceLevel , std::greater<Price>> bids_;  // highest-first
        std::map<Price , PriceLevel> asks_;  // lowest-first
        
        //functor  in c++ - a functor is an object that can be called as if it were a function this is typically achieved by overloading the operator() in a class or struct this allows us to create objects that can be used like functions and can also maintain state if needed in the context of the order book we might use functors for custom sorting or comparison logic when managing price levels or orders for example we could define a functor to compare orders based on their timestamps to implement a first-in-first-out (FIFO) matching algorithm for orders at the same price level


        struct Meta
        {
            Price price;
            Side side;
            Order* ptr;
        };

        std::unordered_map<OrderId , Meta> index_;
    };
}

/*

thiss is thecentral component of the exchange 

design priciple 
1.encapsulation : the order book class encapsulates all the logic and data structures related to managing orders and matching them this allows us to keep the implementation details hidden from other parts of the code and provides a clear interface for interacting with the order book
user can see the public methods like onAdd onCancel onReplace and onExecute to interact with the order book without needing to know how the orders are stored or how the matching algorithm works this separation of concerns makes the code easier to maintain and extend in the future

2.abstraction eg:book.onAdd(order);
the onAdd method abstracts away the complexity of adding an order to the book and potentially matching it with existing orders users of the order book can simply call onAdd with an Order object and receive a vector of TradeEvent objects representing any trades that occurred as a result of adding the order they do not need to understand the internal workings of how orders are stored or how the matching process works this abstraction allows for a cleaner and more intuitive interface for interacting with the order book

3.single responsibility principle : the order book class has a single responsibility which is to manage orders and match them this makes the code easier to understand and maintain since all the logic related to order management and matching is contained within a single class if we need to make changes to how orders are stored or how matching works we can do so within the OrderBook class without affecting other parts of the code this also allows us to easily test the functionality of the order book in isolation from other components of the system

4.information hiding : the internal data structures used to store orders and manage price levels are hidden from users of the order book this allows us to change the implementation details without affecting the public interface for example we could switch from using a std::map to a more efficient data structure for managing price levels without needing to change how users interact with the order book this information hiding helps to reduce coupling between different parts of the code and makes it easier to maintain and extend the functionality of the order book in the future

*/
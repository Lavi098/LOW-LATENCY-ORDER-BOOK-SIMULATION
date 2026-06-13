# pragma once  // pragma once explanation in c++ pragma one is a preprocessor directive used in header files to ensure the file is included only once during coompilation  without this protection  the compiler seee double definitio and throw redefinition errors  by using pragma once we can avoid these errors and improve compilation time as well

# include <cstdint>  // it is a standard c++ header that provides fixed width integer types normally types like int , long , long long can have different sizes on different systems 
// for eg long - 4 bytes on 32 bit system and 8 bytes on 64 bit system but with cstdint we can use int32_t for a 32 bit integer and int64_t for a 64 bit integer ensuring consistent behavior across different platforms

/*
common types 
1.int8_t : 8 bit signed integer
2.uint8_t : 8 bit unsigned integer
3.int16_t : 16 bit signed integer
4.uint16_t : 16 bit unsigned integer
5.int32_t : 32 bit signed integer
6.uint32_t : 32 bit unsigned integer
7.int64_t : 64 bit signed integer
8.uint64_t : 64 bit unsigned integer

*/

namespace orderbook // namespace is used to group related code together and avoid name conflits 
// why do we need namespace  - 
//imaginetwo libraries both defie a class named order 
// without name psace redefinition werror will occur
//:: is the scope resolution operator used to access members of a namespace or class for example orderbook::order refers to the order class defined within the orderbook namespace
{
    using OrderId = uint64_t; // type alias for order id using uint64_t which is a 64 bit unsigned integer
    using Timestamp = uint64_t; // type alias for timestamp using uint64_t which is a 64 bit unsigned integer
    using Price = uint64_t; // type alias for price using uint64_t which is a 64 bit unsigned integer
    using Quantity = uint64_t; // type alias for quantity using uint64_t which is a 64 bit unsigned integer

    enum class Side {Buy , Sell};  // enum (enumerationa variable that can take one value from the given fixed set)
    enum class OrderType {Limit , Market};

struct Order // how is struct different then class  - in c++ struct and class are similar but the main difference is that in struct members are public by default while in class members are private by default  so in struct you can access members directly without needing getter and setter functions while in class you need to define getter and setter functions to access private members
{
    OrderId   id;
    Timestamp ts;
    Side    side;
    OrderType type;
    Price   price;
    Quantity qty;

    Order() = default; //this  line  means that the compiler will generate a default constructor for the Order struct which will initialize all members to their default values (for example 0 for integers and the first value for enums)
  Order(
    OrderId id_,
    Timestamp ts_,
    Side side_,
    OrderType type_,
    Price price_,
    Quantity qty_
) noexcept
:
id(id_),
ts(ts_),
side(side_),
type(type_),
price(price_),
qty(qty_)
{
}

    // : - this is called member intialize list 

/*
What it is: the simple definition of an "order" record (one buy or sell instruction).
Plain purpose: it describes the pieces of information every order carries — an ID, time, buy/sell side, price, size, and whether it’s a limit or market order.
Why we made it: every part of the engine needs to agree on what an order looks like. This single file keeps that shared definition in one place so the whole project uses a consistent format.

*/

};
}
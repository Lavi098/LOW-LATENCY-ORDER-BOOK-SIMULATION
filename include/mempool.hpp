#pragma once
#include <atomic>
#include <cstddef>
#include <new>
#include <type_traits>
#include <utility>

template<typename T, std::size_t Capacity>
class Mempool {
public:
    static_assert(Capacity > 0, "Capacity must be > 0");
    Mempool(bool allowFallback = true) noexcept
        : free_head_(0), allow_fallback_(allowFallback), allocated_(0) {
        for (std::size_t i = 0; i < Capacity - 1; ++i) {
            nodes_[i].next.store(static_cast<int>(i + 1), std::memory_order_relaxed);
        }
        nodes_[Capacity - 1].next.store(-1, std::memory_order_relaxed);
    }

    ~Mempool() noexcept {}

    Mempool(const Mempool&) = delete;
    Mempool& operator=(const Mempool&) = delete;

    template<typename... Args>
    T* allocate(Args&&... args) {
        int head = free_head_.load(std::memory_order_acquire);
        while (head != -1) {
            Node* n = &nodes_[static_cast<std::size_t>(head)];
            int next = n->next.load(std::memory_order_relaxed);
            if (free_head_.compare_exchange_weak(head, next,
                                                 std::memory_order_acq_rel,
                                                 std::memory_order_acquire)) {
                T* obj = reinterpret_cast<T*>(&n->storage);
                new (obj) T(std::forward<Args>(args)...);
                allocated_.fetch_add(1, std::memory_order_relaxed);
                return obj;
            }
        }
        if (allow_fallback_) {
            T* obj = new T(std::forward<Args>(args)...);
            allocated_.fetch_add(1, std::memory_order_relaxed);
            return obj;
        }
        return nullptr;
    }

    void deallocate(T* p) noexcept {
        if (!p) return;
        if (owns(p)) {
            p->~T();
            Node* n = nodeFor(p);
            int idx = static_cast<int>(n - &nodes_[0]);
            int old_head = free_head_.load(std::memory_order_relaxed);
            do {
                n->next.store(old_head, std::memory_order_relaxed);
            } while (!free_head_.compare_exchange_weak(old_head, idx,
                                                      std::memory_order_acq_rel,
                                                      std::memory_order_acquire));
            allocated_.fetch_sub(1, std::memory_order_relaxed);
        } else {
            delete p;
            allocated_.fetch_sub(1, std::memory_order_relaxed);
        }
    }

    bool owns(const T* p) const noexcept {
        const char* ptr = reinterpret_cast<const char*>(p);
        const char* base = reinterpret_cast<const char*>(&nodes_[0].storage);
        const char* end = reinterpret_cast<const char*>(&nodes_[Capacity - 1].storage)
                          + sizeof(nodes_[Capacity - 1].storage);
        return ptr >= base && ptr < end;
    }

    std::size_t capacity() const noexcept { return Capacity; }
    std::size_t allocated() const noexcept { return allocated_.load(std::memory_order_relaxed); }

private:
    struct Node {
        typename std::aligned_storage<sizeof(T), alignof(T)>::type storage;
        std::atomic<int> next;
    };

    static Node* nodeFor(T* p) noexcept {
        constexpr std::size_t off = offsetof(Node, storage);
        return reinterpret_cast<Node*>(reinterpret_cast<char*>(p) - off);
    }

    Node nodes_[Capacity];
    std::atomic<int> free_head_;
    const bool allow_fallback_;
    std::atomic<std::size_t> allocated_;
};

/*
1.waht is <cstddef>
this header provides some fundamental C++ types and utlities realted to memory , sizes , pointer
them ost important is std:: size_t

why we  use size_t instead of int or unsigned int for sizes and counts
1. size_t is an unsigned integer type that is specifically designed to represent sizes and counts in C++ it is guaranteed to be able to represent the maximum size of any object that can be allocated
2. using size_t can help prevent overflow and other issues that can arise when using signed integer types for sizes and counts since size_t is unsigned it cannot represent negative values which can help catch errors at compile time and improve the overall safety of the code

2.waht is <new>

thsi header contains functionalities realted to:
-object creation
-memory allocation 
-placement new
-allocation failures

most important is placementnew
the simple new operator allocate memeory and construct the  object bothe happen together 
but in memory pool we often already have memory 
eg:char buffer[sizeof(Order)];
memeory already exists 
instead of new we sue ne(buffer) order(..);
this is called placment new 


normal new - allocate memeory + construct object 
placement new - construct object only 
in  this case the new construct order type object at the location specified by buffer which is a pre-allocated memory area that can hold an Order object this allows us to separate the memory allocation and object construction steps which is useful in scenarios like memory pools where we want to manage memory more efficiently by reusing pre-allocated memory for multiple objects without needing to allocate and deallocate memory for each object individually


3.what is <type_traits>
it lets u ask the questions about the types an compile time 
eg:
std::is_integral<int>::value  // this will be true because int is an integral type
std::is_integral<float>::value  // this will be false because float is not an integral type
std::is_same<int, int>::value  // this will be true because both


4. what is <utility>
the top3 important things it provide is 
-- std::move - suppose std:vector<int> big(1000000);
now std::vector<int> another = big;
this performs copy 1000000 integers which is very expensve 
move insted std::vector<int> another = std::move(big);
now ownerrship is transferred instead of data copied 


-- std::forward - thsi is advanced used in templates code 

-- std::pair
eg: std:pair<int,int> p {10 , 20};
access:
p.fisrt
p.second
result - 10 20


5. what is <cassert>
this header provides assert(..)
whic is useed to check assumptionsin your program 
think:
this should never happen 
if it will happen
crash immediately 
and tell the programmmer what went wrong

eg: 
int  x = 5;
assert(x>0);
condition : 5>0 - true
program continue
Use assert to verify internal program assumptions and detect programmer errors during development.

if (handle proble)

assert (this proble m should never exist)

waht is static_assert
this is a compile time assertion
eg: static_assert(sizeof(int) == 4, "int must be 4 bytes");
if sizeof(int) is not 4 bytes the compiler will generate an error with the message "int must be 4 bytes" this allows us to catch certain types of errors at compile time rather

what difference between assert and static_assert
assert is a runtime assertion that checks a condition during the execution of the program if the condition is
false the program will terminate and print an error message static_assert is a compile time assertion that checks
a condition during compilation if the condition is false the compiler will generate an error with a specified message assert is used to check assumptions that can only be
verified at runtime while static_assert is used to check assumptions that can be verified at compile time such as type traits or sizeof checks

so comiler cant catch runtime assertions but can catch compile time assertions


->Mempool(const Menpool&) = delete;
this is a copy constructor -  normally c++ allow 
Mempool p1 = p2; or Mempool p2(p1);  this create copy 

general forma of copy constructoor ->ClassName(const ClassName& other);
why is it dangerous fro memory pool 
suppose Mempool p1 contains - 100000 nodes free list atommic counter 
noow Mempool p2 =p1; this will create a copy of p1 including the free list and atomic counter now we have two mempools p1 and p2 that are sharing the same underlying resources this can lead to issues such as double free errors where both p1 and p2 try to free the same memory
by deleting the copy constructor we prevent this kind of copying and ensure that each mempool instance manages its own resources without accidentally sharing them with another instance this helps to maintain the integrity and safety of the memory pool implementation

seond line - Mempool& operator=(const Mempool&) = delete;
this is the copy assignment operator - normally c++ allows
Mempool p1;
Mempool p2;
p1 = p2;  this will copy the contents of p2 into p1
similar to the copy constructor this can lead to issues such as double free errors if both p1 and p2 are managing the same underlying resources by deleting the copy assignment operator we prevent this kind of
copying and ensure that each mempool instance manages its own resources without accidentally sharing them with another instance this helps to maintain the integrity and safety of the memory pool implementation

moodern c++ design priciple - rule of five
1. if a class defines one of the following it should probably explicitly define all five
- destructor
-copy constructor
-copy assignment operator
-move constructor
-move assignment operator

The copy constructor and copy assignment operator of the Memory Pool are deleted to prevent copying of the pool object. A memory pool owns important resources such as preallocated memory blocks, free lists, and allocation metadata. If copying were allowed, either a shallow copy would occur, causing multiple pool objects to manage the same memory and leading to serious issues such as double deletion, memory corruption, and inconsistent allocation states, or a deep copy would be required, which would be expensive and inefficient because all memory blocks and internal data structures would need to be duplicated. Since a memory pool is intended to be a unique resource manager rather than a copyable data object, copying does not make practical sense. Therefore, the copy constructor and copy assignment operator are deleted to enforce unique ownership and ensure safe and efficient resource management.

template<typename... Args> declares a variadic template parameter pack. It allows the function to accept any number of arguments of any types. In the memory pool, it enables 
the allocate() function to construct objects with different constructors while using a single generic implementation.

Args&&... args is a forwarding reference to the parameter pack. It allows the function to perfectly forward the arguments to the constructor of T, preserving their value categories (lvalue or rvalue). This is important for efficiency and correctness when constructing objects in the memory pool, as it allows for optimal use of move semantics when possible.



.load() -> this is a member function of std::atomic that retrieves the current value of the atomic variable. It can take a memory order parameter that specifies the synchronization behavior of the load operation. In the context of the memory pool, it is used to read the current head of the free list in a thread-safe manner.
to read the atomic variable we use .load() to ensure that we get a consistent and up-to-date value of the free head index, which is crucial for correctly managing the free list of memory blocks in a concurrent environment.

std::memory_order_acquire is a memory order that ensures that all memory operations that were performed before the load operation in other threads are visible to the current thread after the load. In the context of the memory pool, 
it is used when loading the free head index to ensure that any changes made to the free list by other threads are properly synchronized and visible to the current thread when it accesses the free list. This helps
(in short getting a valid and up to date value)

memory_order_relaxed = just read the value without any synchronization guarantees this is the weakest memory order and should only be used when you do not need to synchronize with other threads for example when updating a simple counter that does not affect the correctness of the program in the context of the memory pool it can be used for updating the allocated count since it does not affect the correctness of the free list management and does not require synchronization with other threads(just read the value)
memory_order_acquire  readvalue and synchronize with  previous updates

this is lock free programming - by using atomic operations with appropriate memory orderings we can manage shared resources in a concurrent environment without needing to use locks or other synchronization mechanisms which can help improve performance and reduce contention between threads

compare_exchange_weak is a member function of std::atomic that performs an atomic compare-and-swap operation. It compares the current value of the atomic variable with an expected value and, if they are equal, replaces it with a new value. It returns true if the swap was successful and false otherwise. In the context of the memory pool,
it is used to update the free head index in a thread-safe manner when allocating memory blocks from the free list. This allows multiple threads to safely allocate memory without conflicts

synatx of compare_exchange_weak(expected, desired, success_memory_order, failure_memory_order)








*/
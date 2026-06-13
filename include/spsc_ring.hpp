/* spsc - single producer single consumer ring buffer
what is spsc - this is a data structure that allows for efficient communication between a single producer thread and a single consumer thread without the need for locks or other synchronization mechanisms it is typically implemented as a circular buffer where the producer writes data to the buffer and the consumer reads data from the buffer in a thread-safe manner
real life example - in a low-latency trading system we might have a producer thread that receives market data updates from an exchange and a consumer thread that processes these updates to make trading decisions by using an spsc ring buffer we can efficiently pass market data from the producer to the consumer without introducing unnecessary latency or contention between threads this allows us to maintain high performance and responsiveness in the trading system

waht  is ring buffer - this is a fixed-size data structure that uses a single, contiguous block of memory to store data in a circular fashion when the end of the buffer is reached it wraps around to the beginning this allows for efficient use of memory and can help reduce fragmentation in scenarios where data is produced and consumed at different rates





*/

#pragma once
#include <atomic>
#include <cstddef>
#include <type_traits>  
#include <utility>
#include <cassert>
#include <new>

template<typename T, std::size_t Capacity>
class SpscRing {
    static_assert((Capacity & (Capacity - 1)) == 0, "Capacity must be power-of-two");
public:
    using index_t = std::size_t;

    SpscRing() noexcept {
        head_.store(0, std::memory_order_relaxed);
        tail_.store(0, std::memory_order_relaxed);
    }

    ~SpscRing() noexcept {
        index_t h = head_.load(std::memory_order_relaxed);
        index_t t = tail_.load(std::memory_order_relaxed);
        while (h != t) {
            size_t idx = h & mask();
            T* p = reinterpret_cast<T*>(&buffer_[idx]);
            p->~T();
            ++h;
        }
    }

    SpscRing(const SpscRing&) = delete;
    SpscRing& operator=(const SpscRing&) = delete;

    bool try_push(const T& v) noexcept { return emplace_impl(v); }
    bool try_push(T&& v) noexcept { return emplace_impl(std::move(v)); }

    bool try_pop(T& out) noexcept {
        index_t head = head_.load(std::memory_order_relaxed);
        index_t tail = tail_.load(std::memory_order_acquire);
        if (head == tail) return false;
        size_t idx = head & mask();
        T* p = reinterpret_cast<T*>(&buffer_[idx]);
        out = std::move(*p);
        p->~T();
        head_.store(head + 1, std::memory_order_release);
        return true;
    }

    bool empty() const noexcept { return head_.load(std::memory_order_acquire) == tail_.load(std::memory_order_acquire); }
    std::size_t size() const noexcept { return tail_.load(std::memory_order_acquire) - head_.load(std::memory_order_acquire); }
    constexpr std::size_t capacity() const noexcept { return Capacity; }

private:
    template<typename U>
    bool emplace_impl(U&& v) noexcept {
        index_t tail = tail_.load(std::memory_order_relaxed);
        index_t head = head_.load(std::memory_order_acquire);
        if ((tail - head) >= Capacity) return false;
        size_t idx = tail & mask();
        void* slot = &buffer_[idx];
        new (slot) T(std::forward<U>(v));
        tail_.store(tail + 1, std::memory_order_release);
        return true;
    }

    static constexpr std::size_t mask() noexcept { return Capacity - 1; }

    alignas(64) std::atomic<index_t> head_;
    alignas(64) std::atomic<index_t> tail_;
    typename std::aligned_storage<sizeof(T), alignof(T)>::type buffer_[Capacity];
};
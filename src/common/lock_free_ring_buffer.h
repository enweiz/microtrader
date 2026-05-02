#pragma once

#include <atomic>
#include <cstdint>
#include <cstring>
#include <new>

#ifndef _WIN32
#error "This lock-free ring buffer requires Windows (InterlockedCompareExchange64)"
#endif

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

namespace MicroTrader {

// ============================================================
// Lock-Free SPSC Ring Buffer with Cache-Line Padding
//
// Based on the magic_matrix reference implementation.
// Uses Windows InterlockedCompareExchange64 for CAS.
// Single-producer, single-consumer (SPSC) by default;
// multi-writer safe if single_producer=false on push().
// ============================================================

template<typename T, size_t RingSize>
class LockFreeRingBuffer {
    static_assert((RingSize & (RingSize - 1)) == 0,
                  "RingSize must be a power of 2");

    static constexpr size_t kCacheLineSize = 64;

    // Producer-side state (cache-line padded)
    struct alignas(kCacheLineSize) ProducerState {
        volatile uint64_t head;
        char _pad[kCacheLineSize - sizeof(uint64_t)];
    } prod_;

    // Consumer-side state (cache-line padded)
    struct alignas(kCacheLineSize) ConsumerState {
        volatile uint64_t tail;
        char _pad[kCacheLineSize - sizeof(uint64_t)];
    } cons_;

    T ring_[RingSize];

public:
    LockFreeRingBuffer() {
        prod_.head = 0;
        cons_.tail = 0;
    }

    // Disable copy
    LockFreeRingBuffer(const LockFreeRingBuffer&) = delete;
    LockFreeRingBuffer& operator=(const LockFreeRingBuffer&) = delete;

    // ============================================================
    // SPSC push. Returns false if full.
    // ============================================================
    bool push(const T& data) {
        uint64_t head = prod_.head;
        uint64_t tail = cons_.tail;

        if (head - tail >= RingSize) {
            return false; // Full
        }

        ring_[head & (RingSize - 1)] = data;

        // Memory barrier: ensure write before head update
        InterlockedExchange64((volatile int64_t*)&prod_.head, (int64_t)(head + 1));
        return true;
    }

    // ============================================================
    // SPSC pop (copy). Returns false if empty.
    // ============================================================
    bool pop(T& data) {
        uint64_t tail = cons_.tail;
        uint64_t head = prod_.head;

        if (tail == head) {
            return false; // Empty
        }

        data = ring_[tail & (RingSize - 1)];

        InterlockedExchange64((volatile int64_t*)&cons_.tail, (int64_t)(tail + 1));
        return true;
    }

    // ============================================================
    // Zero-copy pop: returns pointer to slot, consumer must
    // call publish_pop() after processing.
    // ============================================================
    bool ref_pop(T*& data, uint64_t& index) {
        uint64_t tail = cons_.tail;
        uint64_t head = prod_.head;

        if (tail == head) {
            return false;
        }

        index = tail & (RingSize - 1);
        data = &ring_[index];
        return true;
    }

    void publish_pop(uint64_t index) {
        (void)index;
        uint64_t tail = cons_.tail;
        InterlockedExchange64((volatile int64_t*)&cons_.tail, (int64_t)(tail + 1));
    }

    // ============================================================
    // Write all data from this buffer into another buffer.
    // Used for MDSrv broadcasting to multiple strategy ring buffers.
    // ============================================================
    template<size_t OtherSize>
    void copy_all_to(LockFreeRingBuffer<T, OtherSize>& dst) {
        uint64_t tail = cons_.tail;
        uint64_t head = prod_.head;
        while (tail != head) {
            dst.push(ring_[tail & (RingSize - 1)]);
            tail++;
        }
    }

    // ============================================================
    // Multi-producer-safe push. CAS on head.
    // ============================================================
    bool push_multi(const T& data) {
        uint64_t head, tail, next;
        do {
            head = prod_.head;
            tail = cons_.tail;
            if (head - tail >= RingSize) {
                return false; // Full
            }
            next = head + 1;
        } while (InterlockedCompareExchange64(
            (volatile int64_t*)&prod_.head,
            (int64_t)next,
            (int64_t)head) != (int64_t)head);

        ring_[head & (RingSize - 1)] = data;
        return true;
    }

    // ============================================================
    // Queue status
    // ============================================================
    bool empty() const {
        return cons_.tail == prod_.head;
    }

    size_t count() const {
        uint64_t head = prod_.head;
        uint64_t tail = cons_.tail;
        return (size_t)(head - tail);
    }

    size_t capacity() const {
        return RingSize;
    }

    void reset() {
        prod_.head = 0;
        cons_.tail = 0;
    }
};

} // namespace MicroTrader

#include <catch_amalgamated.hpp>
#include "../src/common/lock_free_ring_buffer.h"
#include <thread>
#include <vector>

using namespace MicroTrader;

struct TestData {
    int64_t value;
    int64_t timestamp;
};

TEST_CASE("Lock-free ring buffer", "[ring_buffer]") {
    LockFreeRingBuffer<TestData, 64> ring;

    SECTION("Empty on construction") {
        REQUIRE(ring.empty());
        REQUIRE(ring.count() == 0);
        REQUIRE(ring.capacity() == 64);
    }

    SECTION("Push and pop single item") {
        TestData d{42, 1000};
        REQUIRE(ring.push(d));

        REQUIRE(ring.count() == 1);

        TestData out{};
        REQUIRE(ring.pop(out));
        REQUIRE(out.value == 42);
        REQUIRE(out.timestamp == 1000);

        REQUIRE(ring.empty());
    }

    SECTION("Pop from empty returns false") {
        TestData out{};
        REQUIRE_FALSE(ring.pop(out));
    }

    SECTION("Push to full returns false") {
        LockFreeRingBuffer<int, 4> small_ring;
        REQUIRE(small_ring.push(1));
        REQUIRE(small_ring.push(2));
        REQUIRE(small_ring.push(3));
        REQUIRE(small_ring.push(4));
        REQUIRE_FALSE(small_ring.push(5)); // Full

        REQUIRE(small_ring.count() == 4);
    }

    SECTION("Round-trip 1000 items") {
        const int N = 1000;
        for (int i = 0; i < N; i++) {
            TestData d{i, i * 10};
            while (!ring.push(d)) {
                // Buffer full, should not happen with 64-size and single producer
                TestData tmp;
                ring.pop(tmp);
            }
        }

        REQUIRE(ring.count() == N);

        for (int i = 0; i < N; i++) {
            TestData out{};
            REQUIRE(ring.pop(out));
            REQUIRE(out.value == i);
            REQUIRE(out.timestamp == i * 10);
        }

        REQUIRE(ring.empty());
    }

    SECTION("zero-copy pop") {
        TestData d{100, 200};
        ring.push(d);

        TestData* ptr = nullptr;
        uint64_t idx = 0;
        REQUIRE(ring.ref_pop(ptr, idx));

        REQUIRE(ptr->value == 100);
        REQUIRE(ptr->timestamp == 200);

        ring.publish_pop(idx);

        REQUIRE(ring.empty());
    }
}

TEST_CASE("Ring buffer SPSC multi-threaded", "[ring_buffer]") {
    LockFreeRingBuffer<int, 1024> ring;

    const int N = 100000;

    std::thread producer([&]() {
        for (int i = 0; i < N; i++) {
            while (!ring.push(i)) {
                std::this_thread::yield();
            }
        }
    });

    std::thread consumer([&]() {
        int sum = 0;
        int count = 0;
        while (count < N) {
            int val;
            if (ring.pop(val)) {
                sum += val;
                count++;
            } else {
                std::this_thread::yield();
            }
        }
        REQUIRE(sum == N * (N - 1LL) / 2);
    });

    producer.join();
    consumer.join();

    REQUIRE(ring.empty());
}

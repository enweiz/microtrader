#include <catch_amalgamated.hpp>
#include "../src/common/shared_memory.h"
#include "../src/common/lock_free_ring_buffer.h"
#include "../src/common/types.h"
#include <thread>
#include <cstring>

using namespace MicroTrader;

TEST_CASE("Integration: SHM + Ring Buffer end-to-end", "[integration]") {
    SharedMemoryManager shm;
    REQUIRE(shm.create_all_regions(100));

    SECTION("MD Ring Buffer: producer → consumer") {
        char* ring_base = static_cast<char*>(
            shm.get_region_ptr(SharedMemoryManager::REGION_MD_RING));
        REQUIRE(ring_base != nullptr);

        auto* ring = reinterpret_cast<LockFreeRingBuffer<QuoteEvent, RING_BUFFER_SIZE>*>(ring_base);

        // Producer (simulating MDSrv)
        QuoteEvent event;
        event.gen_time_ns = now_ns();
        event.instrument_index = 5;
        event.flags = 1;
        REQUIRE(ring->push(event));

        // Consumer (simulating strategy)
        QuoteEvent received;
        REQUIRE(ring->pop(received));
        REQUIRE(received.instrument_index == 5);
        REQUIRE(received.flags == 1);
    }

    SECTION("Order Request Ring: strategy → TDSrv") {
        char* req_base = static_cast<char*>(
            shm.get_region_ptr(SharedMemoryManager::REGION_TD_REQ));
        REQUIRE(req_base != nullptr);

        auto* req_ring = reinterpret_cast<LockFreeRingBuffer<OrderRequest, RING_BUFFER_SIZE>*>(req_base);

        OrderRequest req;
        req.order_id = 0x010000000001ULL;
        req.instrument_index = 3;
        req.direction = 'B';
        req.offset = 'O';
        req.price = 1000.5;
        req.volume = 5;
        req.price_type = 'L';

        REQUIRE(req_ring->push(req));

        OrderRequest received;
        REQUIRE(req_ring->pop(received));
        REQUIRE(received.order_id == req.order_id);
        REQUIRE(received.price == 1000.5);
        REQUIRE(received.volume == 5);
    }

    SECTION("Order Response Ring: TDSrv → strategy") {
        char* rsp_base = static_cast<char*>(
            shm.get_region_ptr(SharedMemoryManager::REGION_TD_RSP));
        REQUIRE(rsp_base != nullptr);

        auto* rsp_ring = reinterpret_cast<LockFreeRingBuffer<OrderResponse, RING_BUFFER_SIZE>*>(rsp_base);

        OrderResponse resp;
        resp.order_id = 0x020000000001ULL;
        resp.status = 'P';
        resp.filled_price = 1001.0;
        resp.filled_volume = 3;
        resp.volume_left = 2;

        REQUIRE(rsp_ring->push(resp));

        OrderResponse received;
        REQUIRE(rsp_ring->pop(received));
        REQUIRE(received.status == 'P');
        REQUIRE(received.filled_price == 1001.0);
    }

    SECTION("MD SoA: write tick data → read back") {
        MdDataView view;
        REQUIRE(shm.setup_md_view(view));

        // Write tick for instrument index 10
        int idx = 10;
        view.last_price[idx] = 3500.0;
        view.bid_price[0][idx] = 3499.0;
        view.ask_price[0][idx] = 3501.0;
        view.volume[idx] = 12345;
        view.update_time_us[idx] = now_us();

        std::strcpy(view.instrument_ids + idx * MAX_INSTRUMENT_ID_LEN, "rb2506");
        *view.instrument_count = 11;

        // Read back
        REQUIRE(view.last_price[idx] == 3500.0);
        REQUIRE(view.bid_price[0][idx] == 3499.0);
        REQUIRE(view.ask_price[0][idx] == 3501.0);
        REQUIRE(view.volume[idx] == 12345);

        std::string sym(view.instrument_ids + idx * MAX_INSTRUMENT_ID_LEN);
        REQUIRE(sym == "rb2506");
        REQUIRE(*view.instrument_count == 11);
    }
}

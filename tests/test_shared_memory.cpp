#include <catch_amalgamated.hpp>
#include "../src/common/shared_memory.h"
#include "../src/common/types.h"
#include <cstring>
#include <thread>

using namespace MicroTrader;

TEST_CASE("Shared memory manager", "[shm]") {
    SharedMemoryManager shm;

    SECTION("Create and access region") {
        REQUIRE(shm.create_region("test_region_1", 4096));
        REQUIRE(shm.is_region_valid("test_region_1"));

        void* ptr = shm.get_region_ptr("test_region_1");
        REQUIRE(ptr != nullptr);

        // Write and read back
        std::memset(ptr, 0xAB, 4096);
        char* bytes = static_cast<char*>(ptr);
        REQUIRE(bytes[0] == (char)0xAB);
        REQUIRE(bytes[4095] == (char)0xAB);

        shm.close_region("test_region_1");
        REQUIRE_FALSE(shm.is_region_valid("test_region_1"));
    }

    SECTION("Create all standard regions") {
        REQUIRE(shm.create_all_regions(100));
        REQUIRE(shm.is_region_valid(SharedMemoryManager::REGION_CONTROL));
        REQUIRE(shm.is_region_valid(SharedMemoryManager::REGION_MD_DATA));
        REQUIRE(shm.is_region_valid(SharedMemoryManager::REGION_MD_RING));
        REQUIRE(shm.is_region_valid(SharedMemoryManager::REGION_TD_REQ));
        REQUIRE(shm.is_region_valid(SharedMemoryManager::REGION_TD_RSP));
        REQUIRE(shm.is_region_valid(SharedMemoryManager::REGION_ACCOUNT));
    }

    SECTION("Open existing region from another view") {
        // Create in "first process"
        REQUIRE(shm.create_region("test_open_region", 2048));

        // Open in "second process" (simulate with second manager)
        SharedMemoryManager shm2;
        REQUIRE(shm2.open_region("test_open_region"));
        REQUIRE(shm2.is_region_valid("test_open_region"));

        // Write from first, read from second
        void* p1 = shm.get_region_ptr("test_open_region");
        void* p2 = shm2.get_region_ptr("test_open_region");
        REQUIRE(p1 != nullptr);
        REQUIRE(p2 != nullptr);

        *static_cast<int*>(p1) = 12345;
        REQUIRE(*static_cast<int*>(p2) == 12345);
    }

    SECTION("Setup MdDataView") {
        REQUIRE(shm.create_region(SharedMemoryManager::REGION_MD_DATA,
                                   ShmLayout::TOTAL_SIZE));

        MdDataView view;
        REQUIRE(shm.setup_md_view(view));

        REQUIRE(view.last_price != nullptr);
        REQUIRE(view.volume != nullptr);
        REQUIRE(view.instrument_count != nullptr);

        *view.instrument_count = 3;
        view.last_price[0] = 100.5;
        view.last_price[1] = 200.5;
        view.last_price[2] = 300.5;

        REQUIRE(view.last_price[0] == 100.5);
        REQUIRE(view.last_price[1] == 200.5);
        REQUIRE(view.last_price[2] == 300.5);
        REQUIRE(*view.instrument_count == 3);
    }
}

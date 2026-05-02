#pragma once

#include "types.h"
#include <string>
#include <stdexcept>
#include <unordered_map>

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

namespace MicroTrader {

// ============================================================
// SharedMemoryManager
//
// Wraps Windows File Mapping API for creating/opening named
// shared memory regions. Supports SoA (Structure of Arrays)
// layout for market data with named sub-regions.
// ============================================================

class SharedMemoryManager {
public:
    SharedMemoryManager() = default;
    ~SharedMemoryManager();

    // Disable copy
    SharedMemoryManager(const SharedMemoryManager&) = delete;
    SharedMemoryManager& operator=(const SharedMemoryManager&) = delete;

    // ============================================================
    // Create a new shared memory region (creator / Manager side)
    // ============================================================
    bool create_region(const std::string& name, size_t size);

    // ============================================================
    // Open an existing shared memory region (consumer side)
    // ============================================================
    bool open_region(const std::string& name);

    // ============================================================
    // Get pointer to the mapped view for a region
    // ============================================================
    void* get_region_ptr(const std::string& name) const;

    // ============================================================
    // Typed access
    // ============================================================
    template<typename T>
    T* get_region(const std::string& name) const {
        return static_cast<T*>(get_region_ptr(name));
    }

    // ============================================================
    // Close a region
    // ============================================================
    void close_region(const std::string& name);

    // ============================================================
    // Close all regions
    // ============================================================
    void close_all();

    // ============================================================
    // Is the region created/opened?
    // ============================================================
    bool is_region_valid(const std::string& name) const;

    // ============================================================
    // Create all standard MicroTrader regions (Manager side)
    // ============================================================
    bool create_all_regions(size_t max_instruments = MAX_INSTRUMENTS);

    // ============================================================
    // Open all standard MicroTrader regions (consumer side)
    // ============================================================
    bool open_all_regions();

    // ============================================================
    // Set up MdDataView pointers into the SoA region
    // ============================================================
    bool setup_md_view(MdDataView& view);

    // ============================================================
    // Standard region name constants
    // ============================================================
    static constexpr const char* REGION_CONTROL    = "MicroTrader_Control";
    static constexpr const char* REGION_MD_DATA    = "MicroTrader_MD_Data";
    static constexpr const char* REGION_MD_RING    = "MicroTrader_MD_Ring";
    static constexpr const char* REGION_TD_REQ     = "MicroTrader_TD_Req";
    static constexpr const char* REGION_TD_RSP     = "MicroTrader_TD_Rsp";
    static constexpr const char* REGION_ACCOUNT    = "MicroTrader_Account";

private:
    struct Region {
        HANDLE h_file_mapping = nullptr;
        void*  mapped_view    = nullptr;
        size_t size           = 0;
        bool   is_creator     = false;
    };

    std::unordered_map<std::string, Region> regions_;
};

} // namespace MicroTrader

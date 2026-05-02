#include "shared_memory.h"
#include "logger.h"
#include <cstring>

namespace MicroTrader {

SharedMemoryManager::~SharedMemoryManager() {
    close_all();
}

bool SharedMemoryManager::create_region(const std::string& name, size_t size) {
    if (regions_.find(name) != regions_.end()) {
        LOG_WARN("Region '{}' already exists, closing and recreating", name);
        close_region(name);
    }

    Region region;
    region.size = size;
    region.is_creator = true;

    region.h_file_mapping = CreateFileMappingA(
        INVALID_HANDLE_VALUE,   // Use paging file
        nullptr,                // Default security
        PAGE_READWRITE,         // Read/write access
        0,                      // High-order size (0 for <4GB)
        static_cast<DWORD>(size), // Low-order size
        name.c_str()            // Name
    );

    if (region.h_file_mapping == nullptr) {
        LOG_ERROR("CreateFileMapping failed for '{}': {}", name, GetLastError());
        return false;
    }

    region.mapped_view = MapViewOfFile(
        region.h_file_mapping,
        FILE_MAP_ALL_ACCESS,
        0, 0,
        size
    );

    if (region.mapped_view == nullptr) {
        LOG_ERROR("MapViewOfFile failed for '{}': {}", name, GetLastError());
        CloseHandle(region.h_file_mapping);
        return false;
    }

    // Zero-initialize the region
    std::memset(region.mapped_view, 0, size);

    regions_[name] = region;
    LOG_INFO("Created shared memory region '{}' ({} bytes)", name, size);
    return true;
}

bool SharedMemoryManager::open_region(const std::string& name) {
    if (regions_.find(name) != regions_.end()) {
        return true; // Already opened
    }

    Region region;
    region.is_creator = false;

    region.h_file_mapping = OpenFileMappingA(
        FILE_MAP_ALL_ACCESS,
        FALSE,
        name.c_str()
    );

    if (region.h_file_mapping == nullptr) {
        LOG_ERROR("OpenFileMapping failed for '{}': {}", name, GetLastError());
        return false;
    }

    region.mapped_view = MapViewOfFile(
        region.h_file_mapping,
        FILE_MAP_ALL_ACCESS,
        0, 0,
        0 // Map entire file
    );

    if (region.mapped_view == nullptr) {
        LOG_ERROR("MapViewOfFile (open) failed for '{}': {}", name, GetLastError());
        CloseHandle(region.h_file_mapping);
        return false;
    }

    // Get size
    MEMORY_BASIC_INFORMATION mbi;
    if (VirtualQuery(region.mapped_view, &mbi, sizeof(mbi))) {
        region.size = mbi.RegionSize;
    }

    regions_[name] = region;
    LOG_INFO("Opened shared memory region '{}'", name);
    return true;
}

void* SharedMemoryManager::get_region_ptr(const std::string& name) const {
    auto it = regions_.find(name);
    if (it == regions_.end()) {
        return nullptr;
    }
    return it->second.mapped_view;
}

void SharedMemoryManager::close_region(const std::string& name) {
    auto it = regions_.find(name);
    if (it == regions_.end()) {
        return;
    }

    Region& region = it->second;
    if (region.mapped_view) {
        UnmapViewOfFile(region.mapped_view);
        region.mapped_view = nullptr;
    }
    if (region.h_file_mapping) {
        CloseHandle(region.h_file_mapping);
        region.h_file_mapping = nullptr;
    }
    regions_.erase(it);
}

void SharedMemoryManager::close_all() {
    for (auto& [name, region] : regions_) {
        if (region.mapped_view) {
            UnmapViewOfFile(region.mapped_view);
        }
        if (region.h_file_mapping) {
            CloseHandle(region.h_file_mapping);
        }
    }
    regions_.clear();
}

bool SharedMemoryManager::is_region_valid(const std::string& name) const {
    auto it = regions_.find(name);
    return it != regions_.end() && it->second.mapped_view != nullptr;
}

bool SharedMemoryManager::create_all_regions(size_t max_instruments) {
    // Control region
    if (!create_region(REGION_CONTROL, 4096)) return false;

    // Market data SoA region
    if (!create_region(REGION_MD_DATA, ShmLayout::TOTAL_SIZE)) return false;

    // Market data ring buffer region
    size_t md_ring_size = sizeof(QuoteEvent) * RING_BUFFER_SIZE + 128;
    if (!create_region(REGION_MD_RING, md_ring_size)) return false;

    // Order request ring buffer
    size_t td_req_size = sizeof(OrderRequest) * RING_BUFFER_SIZE + 128;
    if (!create_region(REGION_TD_REQ, td_req_size)) return false;

    // Order response ring buffer
    size_t td_rsp_size = sizeof(OrderResponse) * RING_BUFFER_SIZE + 128;
    if (!create_region(REGION_TD_RSP, td_rsp_size)) return false;

    // Account region
    if (!create_region(REGION_ACCOUNT, 8192)) return false;

    // Initialize instrument count
    int* inst_count = get_region<int>(REGION_MD_DATA);
    if (inst_count) {
        *reinterpret_cast<int*>(
            static_cast<char*>(get_region_ptr(REGION_MD_DATA)) + ShmLayout::OFFSET_INSTRUMENT_COUNT
        ) = 0;
    }

    return true;
}

bool SharedMemoryManager::open_all_regions() {
    if (!open_region(REGION_CONTROL)) return false;
    if (!open_region(REGION_MD_DATA)) return false;
    if (!open_region(REGION_MD_RING)) return false;
    if (!open_region(REGION_TD_REQ)) return false;
    if (!open_region(REGION_TD_RSP)) return false;
    if (!open_region(REGION_ACCOUNT)) return false;
    return true;
}

bool SharedMemoryManager::setup_md_view(MdDataView& view) {
    char* base = static_cast<char*>(get_region_ptr(REGION_MD_DATA));
    if (!base) {
        LOG_ERROR("MD Data region not available");
        return false;
    }

    view.last_price     = reinterpret_cast<double*>(  base + ShmLayout::OFFSET_LAST_PRICE);
    view.open_price     = reinterpret_cast<double*>(  base + ShmLayout::OFFSET_OPEN_PRICE);
    view.highest_price  = reinterpret_cast<double*>(  base + ShmLayout::OFFSET_HIGHEST_PRICE);
    view.lowest_price   = reinterpret_cast<double*>(  base + ShmLayout::OFFSET_LOWEST_PRICE);
    view.close_price    = reinterpret_cast<double*>(  base + ShmLayout::OFFSET_CLOSE_PRICE);
    view.upper_limit    = reinterpret_cast<double*>(  base + ShmLayout::OFFSET_UPPER_LIMIT);
    view.lower_limit    = reinterpret_cast<double*>(  base + ShmLayout::OFFSET_LOWER_LIMIT);
    view.volume         = reinterpret_cast<int*>(     base + ShmLayout::OFFSET_VOLUME);
    view.turnover       = reinterpret_cast<double*>(  base + ShmLayout::OFFSET_TURNOVER);
    view.open_interest  = reinterpret_cast<double*>(  base + ShmLayout::OFFSET_OPEN_INTEREST);
    view.update_time_us = reinterpret_cast<int64_t*>( base + ShmLayout::OFFSET_UPDATE_TIME_US);
    view.instrument_ids = base + ShmLayout::OFFSET_INSTRUMENT_IDS;
    view.instrument_count = reinterpret_cast<int*>(   base + ShmLayout::OFFSET_INSTRUMENT_COUNT);

    // Bid/Ask depth arrays
    for (size_t i = 0; i < MAX_ORDER_BOOK_DEPTH; i++) {
        view.bid_price[i]  = reinterpret_cast<double*>(base + ShmLayout::OFFSET_BID_PRICE
                                                       + i * MAX_INSTRUMENTS * sizeof(double));
        view.ask_price[i]  = reinterpret_cast<double*>(base + ShmLayout::OFFSET_ASK_PRICE
                                                       + i * MAX_INSTRUMENTS * sizeof(double));
        view.bid_volume[i] = reinterpret_cast<int*>(   base + ShmLayout::OFFSET_BID_VOLUME
                                                       + i * MAX_INSTRUMENTS * sizeof(int));
        view.ask_volume[i] = reinterpret_cast<int*>(   base + ShmLayout::OFFSET_ASK_VOLUME
                                                       + i * MAX_INSTRUMENTS * sizeof(int));
    }

    return true;
}

} // namespace MicroTrader

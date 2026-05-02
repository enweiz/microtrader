#pragma once

#include <windows.h>
#include "ThostFtdcMdApi.h"
#include "ThostFtdcTraderApi.h"

namespace MicroTrader {

class CtpLoader {
public:
    static CtpLoader& instance();

    bool load();
    void unload();

    bool isMdLoaded() const { return hMdDll_ != nullptr; }
    bool isTdLoaded() const { return hTdDll_ != nullptr; }

    CThostFtdcMdApi* createMdApi(const char* flowPath,
                                  bool bIsUsingUdp = false,
                                  bool bIsMulticast = false,
                                  bool bIsProductionMode = true);

    CThostFtdcTraderApi* createTraderApi(const char* flowPath,
                                          bool bIsProductionMode = true);

    HMODULE getMdHandle() const { return hMdDll_; }
    HMODULE getTdHandle() const { return hTdDll_; }

private:
    CtpLoader() = default;
    ~CtpLoader();
    CtpLoader(const CtpLoader&) = delete;
    CtpLoader& operator=(const CtpLoader&) = delete;

    HMODULE hMdDll_ = nullptr;
    HMODULE hTdDll_ = nullptr;

    using CreateMdApiFn = CThostFtdcMdApi* (*)(const char*, bool, bool, bool);
    using CreateTdApiFn = CThostFtdcTraderApi* (*)(const char*, bool);

    CreateMdApiFn createMdApiFn_ = nullptr;
    CreateTdApiFn createTdApiFn_ = nullptr;
};

} // namespace MicroTrader

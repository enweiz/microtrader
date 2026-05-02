#include "ctp_loader.h"
#include "../common/logger.h"

namespace MicroTrader {

// MSVC mangled export names from gendef (PE32+ / x64)
static const char* MD_DLL_NAME = "thostmduserapi_se.dll";
static const char* TD_DLL_NAME = "thosttraderapi_se.dll";

// CThostFtdcMdApi::CreateFtdcMdApi(char const *,bool,bool,bool)
static const char* CREATE_MD_API_NAME =
    "?CreateFtdcMdApi@CThostFtdcMdApi@@SAPEAV1@PEBD_N1_N@Z";

// CThostFtdcTraderApi::CreateFtdcTraderApi(char const *,bool)
static const char* CREATE_TD_API_NAME =
    "?CreateFtdcTraderApi@CThostFtdcTraderApi@@SAPEAV1@PEBD_N@Z";

CtpLoader& CtpLoader::instance() {
    static CtpLoader loader;
    return loader;
}

CtpLoader::~CtpLoader() {
    unload();
}

bool CtpLoader::load() {
    if (hMdDll_ && hTdDll_) return true;

    // Load MD DLL
    hMdDll_ = LoadLibraryA(MD_DLL_NAME);
    if (!hMdDll_) {
        LOG_ERROR("Failed to load {}: GetLastError={}", MD_DLL_NAME, GetLastError());
        // Continue - MD may not be needed in all processes
    } else {
        createMdApiFn_ = reinterpret_cast<CreateMdApiFn>(
            GetProcAddress(hMdDll_, CREATE_MD_API_NAME));
        if (!createMdApiFn_) {
            LOG_ERROR("Failed to get {} from {}", CREATE_MD_API_NAME, MD_DLL_NAME);
        }
    }

    // Load TD DLL
    hTdDll_ = LoadLibraryA(TD_DLL_NAME);
    if (!hTdDll_) {
        LOG_ERROR("Failed to load {}: GetLastError={}", TD_DLL_NAME, GetLastError());
    } else {
        createTdApiFn_ = reinterpret_cast<CreateTdApiFn>(
            GetProcAddress(hTdDll_, CREATE_TD_API_NAME));
        if (!createTdApiFn_) {
            LOG_ERROR("Failed to get {} from {}", CREATE_TD_API_NAME, TD_DLL_NAME);
        }
    }

    return (hMdDll_ || hTdDll_);
}

void CtpLoader::unload() {
    if (hMdDll_) {
        FreeLibrary(hMdDll_);
        hMdDll_ = nullptr;
        createMdApiFn_ = nullptr;
    }
    if (hTdDll_) {
        FreeLibrary(hTdDll_);
        hTdDll_ = nullptr;
        createTdApiFn_ = nullptr;
    }
}

CThostFtdcMdApi* CtpLoader::createMdApi(const char* flowPath,
                                          bool bIsUsingUdp,
                                          bool bIsMulticast,
                                          bool bIsProductionMode) {
    if (!createMdApiFn_) {
        LOG_ERROR("MD API not loaded - cannot create MdApi");
        return nullptr;
    }
    return createMdApiFn_(flowPath, bIsUsingUdp, bIsMulticast, bIsProductionMode);
}

CThostFtdcTraderApi* CtpLoader::createTraderApi(const char* flowPath,
                                                  bool bIsProductionMode) {
    if (!createTdApiFn_) {
        LOG_ERROR("TD API not loaded - cannot create TraderApi");
        return nullptr;
    }
    return createTdApiFn_(flowPath, bIsProductionMode);
}

} // namespace MicroTrader

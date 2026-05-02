#pragma once

#include "../functions.h"
#include "log4cplus/logger.h"
#include "log4cplus/loggingmacros.h"

#include "IMarketdataSource.h"
#include "ThostFtdcUserApiStruct.h"
#include "ThostFtdcMdApi.h"

class MarketDataSourceCtp :public IMarketdataSource, public CThostFtdcMdSpi
{

  private:
	  ///CTP½Ó¿Ú
	  CThostFtdcMdApi*     _pMarketDataAPI;
	  bool _isMdConnected;
	  bool _isMdLoggedIn;
	  std::atomic<unsigned int> _requestID;
	  std::atomic<unsigned int> _maximumOrderRef;
	  log4cplus::Logger         _logger;
	  log4cplus::Logger         _marketDataLogger;
  public:

	  MarketDataSourceCtp();
	  virtual ~MarketDataSourceCtp() = default;

  public:

	  virtual int startHQ(const MarketDataConfig& config);
	  
	  virtual int stopHQ();

	  virtual int subsMarketData(char *ppInstrumentID[], int nCount);
	 
	  virtual int unsubsMarketData(char *ppInstrumentID[], int nCount);
	  
	  virtual int subsRequestForQuote(char *ppInstrumentID[], int nCount);
	 
	  virtual int unsubsRequestForQuote(char *ppInstrumentID[], int nCount);
	  

  public:

	  virtual void OnFrontConnected();

	  virtual void OnHeartBeatWarning(int nTimeLapse);

	  virtual void OnFrontDisconnected(int nReason);

	  virtual void OnRspUserLogin(CThostFtdcRspUserLoginField *pRspUserLogin, CThostFtdcRspInfoField *pRspInfo, int nRequestID, bool bIsLast);
	  
	  virtual void OnRspUserLogout(CThostFtdcUserLogoutField *pUserLogout, CThostFtdcRspInfoField *pRspInfo, int nRequestID, bool bIsLast);

	  virtual void OnRspError(CThostFtdcRspInfoField *pRspInfo, int nRequestID, bool bIsLast);
	 
	  virtual void OnRspSubMarketData(CThostFtdcSpecificInstrumentField *pSpecificInstrument, CThostFtdcRspInfoField *pRspInfo, int nRequestID, bool bIsLast);
	 
	  virtual void OnRspUnSubMarketData(CThostFtdcSpecificInstrumentField *pSpecificInstrument, CThostFtdcRspInfoField *pRspInfo, int nRequestID, bool bIsLast);
	  
	  virtual void OnRspSubForQuoteRsp(CThostFtdcSpecificInstrumentField *pSpecificInstrument, CThostFtdcRspInfoField *pRspInfo, int nRequestID, bool bIsLast);
	 
	  virtual void OnRspUnSubForQuoteRsp(CThostFtdcSpecificInstrumentField *pSpecificInstrument, CThostFtdcRspInfoField *pRspInfo, int nRequestID, bool bIsLast);
	 
	  virtual void OnRtnDepthMarketData(CThostFtdcDepthMarketDataField *pDepthMarketData);
	 
	  virtual void OnRtnForQuoteRsp(CThostFtdcForQuoteRspField *pForQuoteRsp);
	 
private:
	void initCTP();
	void releaseCTP();
};
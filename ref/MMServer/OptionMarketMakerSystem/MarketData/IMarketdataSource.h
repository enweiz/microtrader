#pragma once
#include <string>
#include "IMarketDataSourceListener.h"
using namespace std;

struct MarketDataConfig 
{
	int sourceId;
	string sourceDes;
	string addr;
	int port;
	string username;
	string passwd;
	string topic;
	bool bSubsMarketdata;
	bool bSubsRfq;
};

class IMarketdataSource
{
 protected:
	 MarketDataConfig _config;
	 IMarketdataSourceListener *pMdSourceListener = nullptr;

 public:
	 virtual int startHQ(const MarketDataConfig& config) = 0;
	 virtual int stopHQ() = 0;

	 virtual int subsMarketData(char *ppInstrumentID[], int nCount) = 0;
	 virtual int unsubsMarketData(char *ppInstrumentID[], int nCount) = 0;

	 virtual int subsRequestForQuote(char *ppInstrumentID[], int nCount) = 0;
	 virtual int unsubsRequestForQuote(char *ppInstrumentID[], int nCount) = 0;

	 void registerMdSourceListener(IMarketdataSourceListener *pListener) { pMdSourceListener = pListener; }
};

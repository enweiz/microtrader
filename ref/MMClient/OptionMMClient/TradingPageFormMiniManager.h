#pragma once

#include <QMap>

#include "TradingPageFormMini.h"

class TradingPageFormMiniManager
{
public:
	static TradingPageFormMiniManager& getInstance()
	{
		static TradingPageFormMiniManager instance;
		return instance;
	}
	virtual ~TradingPageFormMiniManager() = default;

	void cleanupWindows();
	void recordGeometry();

	TradingPageFormMini* getTradingPageMini(ExchangeId exchangeId_, QString underlyingId_, QDate expiryDate_, int level_ = 0, QWidget *parent = Q_NULLPTR);

private:
	TradingPageFormMiniManager() = default;
	TradingPageFormMiniManager(TradingPageFormMiniManager const& other_) = delete;
	TradingPageFormMiniManager(TradingPageFormMiniManager& other_) = delete;
	TradingPageFormMiniManager& operator=(TradingPageFormMiniManager const& rhs_) = delete;

	QMap<QString, TradingPageFormMini*> _tradingPageMiniMap;

	QString getKey(ExchangeId exchangeId_, QString underlyingId_, QDate expiryDate_, int level_);
};
#include "TradingPageFormMiniManager.h"

#include <QSettings>

TradingPageFormMini* TradingPageFormMiniManager::getTradingPageMini(ExchangeId exchangeId_, QString underlyingId_, QDate expiryDate_, int level_, QWidget *parent)
{
	auto key = getKey(exchangeId_, underlyingId_, expiryDate_, level_);
	TradingPageFormMini* tradingPage = Q_NULLPTR;
	if (_tradingPageMiniMap.contains(key))
	{
		tradingPage = _tradingPageMiniMap[key];
	}
	if (tradingPage == Q_NULLPTR)
	{
		tradingPage = new TradingPageFormMini(exchangeId_, underlyingId_, expiryDate_, level_, parent);
		_tradingPageMiniMap[key] = tradingPage;

		QSettings dialogPositions(CONFIG_FILE_PATH, QSettings::IniFormat);
		dialogPositions.beginGroup("TradingPageMiniGeometries");
		QRect geometry = dialogPositions.value(key).toRect();
		if (geometry != QRect())
		{
			tradingPage->setGeometry(geometry);
		}
		dialogPositions.endGroup();
	}

	return tradingPage;
}

void TradingPageFormMiniManager::recordGeometry()
{
	QSettings dialogPositions(CONFIG_FILE_PATH, QSettings::IniFormat);
	dialogPositions.beginGroup("TradingPageMiniGeometries");
	for (auto& key : _tradingPageMiniMap.keys())
	{
		auto tradingPage = _tradingPageMiniMap[key];
		if (tradingPage)
		{
			dialogPositions.setValue(key, tradingPage->geometry());
		}
	}
	dialogPositions.endGroup();
}

QString TradingPageFormMiniManager::getKey(ExchangeId exchangeId_, QString underlyingId_, QDate expiryDate_, int level_)
{
	return ExchangeIdText[exchangeId_] + "-" + underlyingId_ + "-" + expiryDate_.toString("yyyy-MM-dd") + "-" + QString::number(level_);
}

void TradingPageFormMiniManager::cleanupWindows()
{
	for (auto page : _tradingPageMiniMap)
	{
		if (page)
		{
			page->close();
		}
	}
}
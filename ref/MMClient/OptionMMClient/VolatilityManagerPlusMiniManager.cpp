#include "VolatilityManagerPlusMiniManager.h"

VolatilityManagerPlusMini* VolatilityManagerPlusMiniManager::getVolatilityManagerPlusMini(ExchangeId exchangeId_, QString underlyingId_, QWidget *parent)
{
	auto key = getKey(exchangeId_, underlyingId_);
	VolatilityManagerPlusMini* volatilityManager = Q_NULLPTR;
	if (_volatilityManagerPlusMiniMap.contains(key))
	{
		volatilityManager = _volatilityManagerPlusMiniMap[key];

		// 二次确认，解决删除合约后弹框不一致问题 [9/7/2020 liujl5]		 
		if (underlyingId_ != volatilityManager->getUnderlying())
		{
			volatilityManager = Q_NULLPTR;
		}
		
	}
	if (volatilityManager == Q_NULLPTR)
	{
		volatilityManager = new VolatilityManagerPlusMini(exchangeId_, underlyingId_, parent);
		volatilityManager->resize(800, 600);
		_volatilityManagerPlusMiniMap[key] = volatilityManager;
	}

	return volatilityManager;
}

QString VolatilityManagerPlusMiniManager::getKey(ExchangeId exchangeId_, QString underlyingId_)
{
	return ExchangeIdText[exchangeId_] + "-" + underlyingId_;
}
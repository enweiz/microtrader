#pragma once

#include <QMap>

#include "VolatilityManagerPlusMini.h"

class VolatilityManagerPlusMiniManager
{
public:
	static VolatilityManagerPlusMiniManager& getInstance()
	{
		static VolatilityManagerPlusMiniManager instance;
		return instance;
	}
	virtual ~VolatilityManagerPlusMiniManager() = default;

	void cleanupWindows();

	VolatilityManagerPlusMini* getVolatilityManagerPlusMini(ExchangeId exchangeId_, QString underlyingId_, QWidget *parent = Q_NULLPTR);

private:
	VolatilityManagerPlusMiniManager() = default;
	VolatilityManagerPlusMiniManager(VolatilityManagerPlusMiniManager const& other_) = delete;
	VolatilityManagerPlusMiniManager(VolatilityManagerPlusMiniManager& other_) = delete;
	VolatilityManagerPlusMiniManager& operator=(VolatilityManagerPlusMiniManager const& rhs_) = delete;

	QMap<QString, VolatilityManagerPlusMini*> _volatilityManagerPlusMiniMap;

	QString getKey(ExchangeId exchangeId_, QString underlyingId_);
};
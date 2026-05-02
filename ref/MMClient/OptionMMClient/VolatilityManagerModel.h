#pragma once
#include <QObject>

#include "VolatilityCurve.h"
#include "MessageService.h"

class VolatilityManagerModel : public QObject, public cms::MessageListener
{
	Q_OBJECT

public:
	static VolatilityManagerModel& getInstance()
	{
		static VolatilityManagerModel instance;
		return instance;
	}

	virtual ~VolatilityManagerModel() = default;

	bool initializeData();

	void onMessage(cms::Message const*) override;

	std::shared_ptr<VolatilityCurve> getCurveByName(QString curveName_) const {	return _data.value(curveName_);	}
	std::shared_ptr<VolatilityCurve> getCurrentCurve(ExchangeId exchangeId_, QString underlyingId_, QDate expiryDate_);
	QVector<std::shared_ptr<VolatilityCurve>> getAllCurvesForExpiry(ExchangeId exchangeId_, QString underlyingId_, QDate expiryDate_);

	std::pair<bool, bool> getAppliedCurveFitCondition(ExchangeId exchangeId_, QString underlyingId_, QDate expiryDate_);
	void autoForceRefit(ExchangeId exchangeId_, QString underlyingId_, QDate expiryDate_);
	bool isEditing(QString curveName_) { return _editingCurves.contains(curveName_); }

private:
	void setupMQSession();
private:
	VolatilityManagerModel(QObject *parent = Q_NULLPTR);
	VolatilityManagerModel(VolatilityManagerModel const&) = delete;
	VolatilityManagerModel(VolatilityManagerModel &) = delete;
	VolatilityManagerModel& operator=(VolatilityManagerModel const&) = delete;
	VolatilityManagerModel& operator=(VolatilityManagerModel &) = delete;

	QMap<QString, std::shared_ptr<VolatilityCurve>> _data;
	QMap<ExchangeId, QMap<QString, QMap<QDate, std::shared_ptr<VolatilityCurve>>>> _dataMap;
	QMap<QString, std::shared_ptr<VolatilityCurve>> _editingCurves;

	std::unique_ptr<cms::Session> _session;
	std::unique_ptr<cms::Destination> _destinationS2C;
	std::unique_ptr<cms::Destination> _destinationC2S;
	std::unique_ptr<cms::MessageProducer> _producer;
	std::unique_ptr<cms::MessageConsumer> _consumer;

	bool _isDataInitialized = false;

public slots:
	void onDataGet(std::shared_ptr<cms::MapMessage> message_);
	void onDataNew(std::shared_ptr<cms::MapMessage> message_);
	void onDataUpdate(std::shared_ptr<cms::MapMessage> message_);

	void addCurve(ExchangeId exchangeId_, QString underlyingId_, QDate expiryDate_, QString curveName_, CurveTypeId curveTypeId_, double minSigma, double maxSigma, double minSpot, double maxSpot);
	void setCurve(ExchangeId exchangeId_, QString underlyingId_, QDate expiryDate_, QString curveName_);

	void onEdit(QString const& curveName_);
	void onSave(QString const& curveName_);
	void onRevert(QString const& curveName_);
	void onRequestRefit(QString const& curveName_);
	void onBackUp();
	void onShowBackUp(bool checked=false);

signals:
	void dataGet(std::shared_ptr<cms::MapMessage> curveData_);
	void currentAppliedCurveChanged(ExchangeId exchangeId_, QString const& underlyingId_, QDate const& expiryDate_, std::shared_ptr<VolatilityCurve> curve_);
};

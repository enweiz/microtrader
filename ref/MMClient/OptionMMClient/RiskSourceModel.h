#pragma once

#include "TreeItem.h"
#include "DataTypes.h"
#include "ModifiableColumnColorModel.h"

#include <QAbstractItemModel>
#include <QMap>
#include <QTimer>

#include <cms/Connection.h>
#include <cms/Session.h>
#include <cms/MapMessage.h>
#include <chrono>
enum class RiskColumn
{
	ID,
	NETPOSITION,
	LONGPOSITION,
	SHORTPOSITION,
	SKEWCASHDELTA,
	SKEWCASHGAMMA,
	VEGA,
	THETA,
	SLOPE,
	MARKETPOSITIONPNL,
	MARKETTRADINGPNL,
	THEORETICALPOSITIONPNL,
	THEORETICALTRADINGPNL,
	THEORETICALPRERESETPOSITIONPNL,
	THEORETICALPRORESETTRADINGPNL,
	PNLADJUSTMENT,

	COUNT,
};

struct RiskDataNew
{
	enum class Type
	{
		PORTFOLIO,
		EXCHANGE,
		UNDERLYING,
		EXPIRY,
		INSTRUMENT,
		RESPONDINGS,
		UNKNOWN,
	};
	static QMap<Type, QString> typeText;

	Type type = Type::UNKNOWN;
	QString instrumentId;
	QString underlyingId;
	int portfolioId;
	ExchangeId exchangeId = ExchangeId::UNKNOWN_EXCHANGE;
	QDate expiryDate;
	int longPosition = 0;
	int shortPosition = 0;
	double skewCashDelta = 0;
	double skewCashGamma = 0;
	double vega = 0;
	double theta = 0;
	//double slope = 0;
	QDateTime updateTime;
	//double marketPositionPnl = 0;
	//double marketTradingPnl = 0;
	//double theoreticalPositionPnl = 0;
	double theoreticalTradingPnl = 0;
	//double theoreticalVolatility = 0;
	//double theoreticalPrice = 0;
	//double theoreticalBasePrice = 0;
	double theoreticalBeforeResetPositionPnL = 0;
	double theoreticalAfterResetTradingPnL = 0;

	RiskDataNew plus(const RiskDataNew& rhs) const
	{
		RiskDataNew ret = *this;
		if (instrumentId == rhs.instrumentId)
		{
			ret.longPosition += rhs.longPosition;
			ret.shortPosition += rhs.shortPosition;
			ret.skewCashDelta += rhs.skewCashDelta;
			ret.skewCashGamma += rhs.skewCashGamma;
			ret.vega += rhs.vega;
			ret.theta += rhs.theta;
			ret.theoreticalTradingPnl += rhs.theoreticalTradingPnl;
			ret.theoreticalBeforeResetPositionPnL += rhs.theoreticalBeforeResetPositionPnL;
			ret.theoreticalAfterResetTradingPnL += rhs.theoreticalAfterResetTradingPnL;
		}
		return ret;
	}
	QString getLog();
};
Q_DECLARE_METATYPE(RiskDataNew)
Q_DECLARE_METATYPE(TreeItem<RiskDataNew>*)

void TreeItem<RiskDataNew>::updateData();
void TreeItem<RiskDataNew>::childSort();

class RiskSourceModel : public QAbstractItemModel, public ModifiableColumnColorModel, public cms::MessageListener
{
	Q_OBJECT

public:
	static RiskSourceModel& getInstance()
	{
		static RiskSourceModel instance;
		return instance;
	}
	~RiskSourceModel();

	QVariant data(const QModelIndex &index, int role) const override;
	Qt::ItemFlags flags(const QModelIndex &index) const override;
	QVariant headerData(int section, Qt::Orientation orientation,
		int role = Qt::DisplayRole) const override;
	QModelIndex index(int row, int column,
		const QModelIndex &parent = QModelIndex()) const override;
	QModelIndex parent(const QModelIndex &index) const override;
	int rowCount(const QModelIndex &parent = QModelIndex()) const override;
	int columnCount(const QModelIndex &parent = QModelIndex()) const override;
	bool hasChildren(const QModelIndex &parent = QModelIndex()) const override;
	static const QVector<QString>& getColumnHeaders();

	TreeItem<RiskDataNew>* getData() { return _data; }
	bool initializeData();
	void rebuildRiskTree();
	void initializeColor();
	void updatePositions(const QString& positions_);
	void adjustPortfolio(int originPortfolioId_, int targetPortfolioId_, QString& adjustData_);
	void resetPnL();

	void setTextColorByColumn(int column_, QColor color_) override;
	void setBackgroundColorByColumn(int column_, QColor color_) override;
	QColor getTextColorByColumn(int column_) const override;
	QColor getBackgroundColorByColumn(int column_) const override;

	double getInstrumentPnlAdjustment(QString instrumentId_);
	void setInstrumentPnlAdjustment(QString instrumentId_, double adjustment_);

	void queryRiskMatrix();
	void onRiskMatrixGetOld(cms::MapMessage const*);
	std::vector<int> getRiskMatrix(QString underlyinig_) { return _riskMatrixMap[underlyinig_]; }

	void queryRiskMatrixDetail(QString underlying_, int SChangePercent_, int volChangePercent_);
	void onRiskMatrixDetailGetOld(cms::MapMessage const*);
	QMap<QString, int> getRiskMatrixDetail(QString underlying_, int SChangePercent_, int volChangePercent_)
	{
		auto key = getRiskMatrixDetailMapKey(underlying_, SChangePercent_, volChangePercent_);
		return _riskMatrixDetailMap[key];
	}

	QPolygonF theoreticalTradingPnLSnapShot(RiskDataNew::Type riskType_, int portfolioId_, ExchangeId exchange_ = ExchangeId::EXCHANGE_UNINITIALIZED, QString underlying_ = "", QString expiryString_ = "", double strike_ = 0.0, CallPut callPut_ = CallPut::UNINITIALIZED);
	QPolygonF theoreticalPreResetPositionPnLSnapShot(RiskDataNew::Type riskType_, int portfolioId_, ExchangeId exchange_ = ExchangeId::EXCHANGE_UNINITIALIZED, QString underlying_ = "", QString expiryString_ = "", double strike_ = 0.0, CallPut callPut_ = CallPut::UNINITIALIZED);
	QPolygonF theoreticalProResetTradingPnLSnapShot(RiskDataNew::Type riskType_, int portfolioId_, ExchangeId exchange_ = ExchangeId::EXCHANGE_UNINITIALIZED, QString underlying_ = "", QString expiryString_ = "", double strike_ = 0.0, CallPut callPut_ = CallPut::UNINITIALIZED);
	QPolygonF deltaSnapShot(RiskDataNew::Type riskType_, int portfolioId_, ExchangeId exchange_ = ExchangeId::EXCHANGE_UNINITIALIZED, QString underlying_ = "", QString expiryString_ = "", double strike_ = 0.0, CallPut callPut_ = CallPut::UNINITIALIZED);
	QPolygonF vegaSnapShot(RiskDataNew::Type riskType_, int portfolioId_, ExchangeId exchange_ = ExchangeId::EXCHANGE_UNINITIALIZED, QString underlying_ = "", QString expiryString_ = "", double strike_ = 0.0, CallPut callPut_ = CallPut::UNINITIALIZED);
	QPolygonF gammaSnapShot(RiskDataNew::Type riskType_, int portfolioId_, ExchangeId exchange_ = ExchangeId::EXCHANGE_UNINITIALIZED, QString underlying_ = "", QString expiryString_ = "", double strike_ = 0.0, CallPut callPut_ = CallPut::UNINITIALIZED);
	void saveData();
	QString getLog();

	RiskDataNew getRiskByInstrumentId(QString instrumentId_)
	{
		RiskDataNew ret;
		if (_riskDataMap.contains(instrumentId_))
		{
			ret.instrumentId = instrumentId_;
			for (auto risk : _riskDataMap[instrumentId_])
			{
				ret = ret.plus(risk);
			}
		}
		return ret;
	}
	RiskDataNew getRiskOfPortfolioByInstrumentId(int portfolioId_, QString instrumentId_)
	{
		RiskDataNew ret;
		if (_riskDataMap.contains(instrumentId_) && _riskDataMap[instrumentId_].contains(portfolioId_))
		{
			ret = _riskDataMap[instrumentId_][portfolioId_];
		}
		return ret;
	}

private:
	void setupMQSession();
	void onMessage(cms::Message const*);
	RiskDataNew parseMessage(cms::MapMessage const*);

signals:
	void newDataGot();
	void initializeFailed();
	void riskMatrixRefreshed();
	void riskMatrixDetailRefreshed(QString, int, int);

	//  [8/3/2020 liujl5]
	void dataGot(const RiskDataNew& riskData_);
	void dataRiskMatrixGot(const QMap<QString, std::vector<int>>& mapMatrixs);
	void dataRiskMatrixDetailGot(const QString& underlying
		, int SChangePercent, int volChangePercent, const QString& detail);


public slots:
	void onDataGet(const RiskDataNew &riskData_);
	void onRiskMatrixDetailGet(const QString& underlying
		, int SChangePercent, int volChangePercent, const QString& detail);
	void onRiskMatrixGet(const QMap<QString, std::vector<int>>& mapMatrixs);

private slots:
	void updateData();

private:
	RiskSourceModel(QObject *parent = Q_NULLPTR);

	QMap<RiskColumn, QString> _columnHeader
	{
		{RiskColumn::ID, ""},
		{RiskColumn::NETPOSITION, "Net Pos" },
		{RiskColumn::LONGPOSITION, "L. Pos"},
		{RiskColumn::SHORTPOSITION, "S. Pos"},
		{RiskColumn::SKEWCASHDELTA, "CashDelta"},
		{RiskColumn::SKEWCASHGAMMA, "CashGamma"},
		{RiskColumn::VEGA, "Vega"},
		{RiskColumn::THETA, "Theta"},
		{RiskColumn::SLOPE, "SlopeRisk"},
		{RiskColumn::MARKETPOSITIONPNL, "DayP(mkt)"},
		{RiskColumn::MARKETTRADINGPNL, "DayT(mkt)"},
		{RiskColumn::THEORETICALPOSITIONPNL, "DayP(theo)"},
		{RiskColumn::THEORETICALTRADINGPNL, "DayT(theo)"},
		{RiskColumn::THEORETICALPRERESETPOSITIONPNL, "ResetP Chg.(theo)"},
		{RiskColumn::THEORETICALPRORESETTRADINGPNL, "ResetT(theo)"},
		{RiskColumn::PNLADJUSTMENT, "PnL Adj."},
	};
	static const QVector<QString> _headers;

	TreeItem<RiskDataNew>* _data; 
	QMap<QString, QMap<int, RiskDataNew>> _riskDataMap;
	QMap<QString, double> _pnlAdjustMap;
	bool _isDataInitialized = false;
	QTimer* _updateTimer = Q_NULLPTR;

	std::unique_ptr<cms::Session> _session;
	std::unique_ptr<cms::Destination> _destinationS2C;
	std::unique_ptr<cms::Destination> _destinationC2S;
	std::unique_ptr<cms::MessageProducer> _producer;
	std::unique_ptr<cms::MessageConsumer> _consumer;

	QVector<QPair<QColor, QColor>> _columnColor;
	std::chrono::steady_clock::time_point _lastUpdateTime;

	QTimer* _saveRiskSnapshotTimer = Q_NULLPTR;

	QMap<int, QPolygonF> _portfolioTheoreticalTradingPnLSnapShotCache;
	QMap<int, QPolygonF> _portfolioTheoreticalPreResetPositionPnLSnapShotCache;
	QMap<int, QPolygonF> _portfolioTheoreticalProResetTradingPnLSnapShotCache;
	QMap<int, QPolygonF> _portfolioDeltaSnapShotCache;
	QMap<int, QPolygonF> _portfolioVegaSnapShotCache;
	QMap<int, QPolygonF> _portfolioGammaSnapShotCache;

	QMap<int, QMap<ExchangeId, QPolygonF>> _exchangeTheoreticalTradingPnLSnapShotCache;
	QMap<int, QMap<ExchangeId, QPolygonF>> _exchangeTheoreticalPreResetPositionPnLSnapShotCache;
	QMap<int, QMap<ExchangeId, QPolygonF>> _exchangeTheoreticalProResetTradingPnLSnapShotCache;
	QMap<int, QMap<ExchangeId, QPolygonF>> _exchangeDeltaSnapShotCache;
	QMap<int, QMap<ExchangeId, QPolygonF>> _exchangeVegaSnapShotCache;
	QMap<int, QMap<ExchangeId, QPolygonF>> _exchangeGammaSnapShotCache;

	QMap<int, QMap<ExchangeId, QMap<QString, QPolygonF>>> _underlyingTheoreticalTradingPnLSnapShotCache;
	QMap<int, QMap<ExchangeId, QMap<QString, QPolygonF>>> _underlyingTheoreticalPreResetPositionPnLSnapShotCache;
	QMap<int, QMap<ExchangeId, QMap<QString, QPolygonF>>> _underlyingTheoreticalProResetTradingPnLSnapShotCache;
	QMap<int, QMap<ExchangeId, QMap<QString, QPolygonF>>> _underlyingDeltaSnapShotCache;
	QMap<int, QMap<ExchangeId, QMap<QString, QPolygonF>>> _underlyingVegaSnapShotCache;
	QMap<int, QMap<ExchangeId, QMap<QString, QPolygonF>>> _underlyingGammaSnapShotCache;

	QMap<int, QMap<ExchangeId, QMap<QString, QMap<QString, QPolygonF>>>> _expiryTheoreticalTradingPnLSnapShotCache;
	QMap<int, QMap<ExchangeId, QMap<QString, QMap<QString, QPolygonF>>>> _expiryTheoreticalPreResetPositionPnLSnapShotCache;
	QMap<int, QMap<ExchangeId, QMap<QString, QMap<QString, QPolygonF>>>> _expiryTheoreticalProResetTradingPnLSnapShotCache;
	QMap<int, QMap<ExchangeId, QMap<QString, QMap<QString, QPolygonF>>>> _expiryDeltaSnapShotCache;
	QMap<int, QMap<ExchangeId, QMap<QString, QMap<QString, QPolygonF>>>> _expiryVegaSnapShotCache;
	QMap<int, QMap<ExchangeId, QMap<QString, QMap<QString, QPolygonF>>>> _expiryGammaSnapShotCache;

	QMap<int, QMap<ExchangeId, QMap<QString, QMap<QString, QMap<double, QMap<CallPut, QPolygonF>>>>>> _instrumentTheoreticalTradingPnLSnapShotCache;
	QMap<int, QMap<ExchangeId, QMap<QString, QMap<QString, QMap<double, QMap<CallPut, QPolygonF>>>>>> _instrumentTheoreticalPreResetPositionPnLSnapShotCache;
	QMap<int, QMap<ExchangeId, QMap<QString, QMap<QString, QMap<double, QMap<CallPut, QPolygonF>>>>>> _instrumentTheoreticalProResetTradingPnLSnapShotCache;
	QMap<int, QMap<ExchangeId, QMap<QString, QMap<QString, QMap<double, QMap<CallPut, QPolygonF>>>>>> _instrumentDeltaSnapShotCache;
	QMap<int, QMap<ExchangeId, QMap<QString, QMap<QString, QMap<double, QMap<CallPut, QPolygonF>>>>>> _instrumentVegaSnapShotCache;
	QMap<int, QMap<ExchangeId, QMap<QString, QMap<QString, QMap<double, QMap<CallPut, QPolygonF>>>>>> _instrumentGammaSnapShotCache;

	QMap<QString, std::vector<int>> _riskMatrixMap;
	QMap<QString, QMap<QString, int>> _riskMatrixDetailMap;
	QString getRiskMatrixDetailMapKey(QString underlying_, int SChangePercent_, int volChangePercent_);

	QFont     _dark_f;
};

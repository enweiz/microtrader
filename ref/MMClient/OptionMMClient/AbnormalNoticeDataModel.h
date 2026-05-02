#pragma once

#include "DataTypes.h"
#include "ContractWindow.h"

#include <vector>
#include <QDateTime>
#include <optional>

enum class AbnormalStatus : unsigned char
{
	UNHANDLED,
	HANDLED,

	UNKNOWN,
};
const QMap<AbnormalStatus, QString> ABNORMAL_STATUS_TEXT
{
	{AbnormalStatus::UNHANDLED, "Unhandled"},
	{AbnormalStatus::HANDLED, "Handled"},

	{AbnormalStatus::UNKNOWN, "Unknown"},
};
struct AbnormalNoticeData
{
	int id = -1;
	AbnormalNoticeType type = AbnormalNoticeType::UNKNOWN;
	ClientInformationSource source = ClientInformationSource::UNKNOWN;
	AbnormalStatus status = AbnormalStatus::UNKNOWN;
	QString message = "";
	QDateTime noticeTimestamp;
	QDateTime relieveTimestamp;
	//合约标记
	QString instrumentId = "";
	int level = 0;
};
Q_DECLARE_METATYPE(AbnormalNoticeData)
Q_DECLARE_METATYPE(std::shared_ptr<AbnormalNoticeData>)

enum class AbnormalNoticeColumnHeader
{
	HANDLE_BUTTON,
	ID,
	TYPE,
	SOURCE,
	STATUS,
	MESSAGE,
	LEVEL,
	INSTRUMENTID,
	NOTICETIMESTAMP,
	RELIEVETIMESTAMP,

	Count
};

class AbnormalNoticeDataModel : public QAbstractTableModel
{
	Q_OBJECT

public:
	static AbnormalNoticeDataModel & getInstance()
	{
		static AbnormalNoticeDataModel instance;
		return instance;
	}
	virtual ~AbnormalNoticeDataModel() = default;

	int rowCount(const QModelIndex &parent = QModelIndex()) const override;
	int columnCount(const QModelIndex &parent = QModelIndex()) const override;
	QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
	QVariant headerData(int section, Qt::Orientation orientation, int role = Qt::DisplayRole) const override;

	static const QMap<AbnormalNoticeColumnHeader, QString> headerText;

	bool initializeData();
	void initIns(QString instrumentId_);
	void deleteIns(QString instrumentId_);
	void initTenure(ExchangeId exchangeId_, QString underlyingId_, QDate expiryDate_);
	void initUnderlying(ExchangeId exchangeId_, QString underlyingId_);
	void setBidSideTraded(QString instrumentId_, int level_, int bidSideTraded_);
	void setAskSideTraded(QString instrumentId_, int level_, int askSideTraded_);
	void setAskSideAllowed(QString instrumentId_, int level_, int askSideAllowed_);
	void setBidSideAllowed(QString instrumentId_, int level_, int bidSideAllowed_);
	void setRetries(QString instrumentId_, int level_, int retries_);
	void setMaxRetries(QString instrumentId_, int level_, int maxRetries_);
	void setObligationPercents(ExchangeId exchangeId_, QString underlyingId_, QDate expiryDate_, std::optional<double> obligationPercents_);
	void setPanicModeMultiplier(ExchangeId exchangeId_, QString underlyingId_, QDate expiryDate_, int panicModeMultiplier_);
	void setVolatilityFitCondition(ExchangeId exchange_, QString underlying_, QDate expiryDate_, bool isSuccesFit_, bool isAutoFit_);
	void setSentOrderNum(ExchangeId exchange_, QString underlying_, int sentOrderNum);

	//  非持续询价回报[6/8/2020 liujl5] 
	void setNonContinuousQuote(QString instrumentId_);
	QMap<QString, QString> _nonContinuousMap;
	//  tenureId to row [9/7/2020 liujl5]
	QMap<QString,qint32>   _nonTenureIdToIndexMap;
	qint32    _nonContinuousUnHandledCount = 0;

	void doHandle(int id_);
	void cleanupWindows();

private:
	struct InstrumentConditionData
	{
		std::vector<int> bidSideTraded;
		std::vector<int> askSideTraded;
		std::vector<int> bidSideAllowed;
		std::vector<int> askSideAllowed;
		std::vector<int> retries;
		std::vector<int> maxRetries;
	};
	struct TenureConditionData
	{
		std::optional<double> obligationPercent;
		int panicModeMultiplier;
		bool isSuccessFit;
		bool isAutoFit;
	};
	struct UnderlyingConditionData
	{
		int passedTime;
		int orderSentNum;
	};

	AbnormalNoticeDataModel(QObject *parent = Q_NULLPTR);
	AbnormalNoticeDataModel(AbnormalNoticeDataModel & other_) = delete;
	AbnormalNoticeDataModel(AbnormalNoticeDataModel const& other_) = delete;
	AbnormalNoticeDataModel& operator=(AbnormalNoticeDataModel const& rhs) = delete;

	QVector<AbnormalNoticeData> _data;
	
	QMap<QString, int> _bidSideTradeFullMap;
	QMap<QString, int> _askSideTradeFullMap;
	QMap<QString, int> _retryFullMap;
	QMap<QString, int> _obligationPercentLowMap;
	QMap<QString, int> _panicModeMap;
	QMap<QString, int> _volNotFitMap;
	QMap<QString, int> _totalSentOrderAlertMap;
	QMap<QString, int> _timeRatioSentOrderAlertMap;

	//  [7/1/2020 liujl5]
	QMap<QString, QSet<QString> > _retryFullTenureMap;
	QMap<QString, int> _retryFullTenureIdMap;

	//  [7/9/2020 liujl5]
	QTimer* _timer;

	QMap<QString, InstrumentConditionData> _instrumentConditionMap;
	QMap<QString, TenureConditionData> _tenureConditionMap;
	QMap<QString, UnderlyingConditionData> _underlyingConditionMap;
	QList<QString> getUnhandledInstruments();
	void showAbnormalWindow();

	bool isPanicMultiplierAbnormal(int panicModeMultiplier_);
	bool isObligationPercentAbnormal(std::optional<double> obligationPercents_);
	bool isFitConditionAbnormal(bool isSuccessFit, bool isAutoFit);
	QPair<bool, bool> isSentOrderNumAbnormal(ExchangeId exchange_, int passedTime, int sentOrderNum);

	QVector<ContractWindow*> _contractWindows;

	QString getKey(ExchangeId exchange_, QString underlying_, QDate expiryDate_);
	int getTradingPassedTime(ExchangeId exchange_);//s

signals:
	void warning();

public slots :
	void timeout();
};
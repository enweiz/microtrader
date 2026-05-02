#pragma once
#include <QAbstractTableModel>
#include <QTimer>
#include <memory>

#include "DataTypes.h"

enum class OrderBookAreaType
{
	BID,
	ASK,
	MID,
};

struct LighteningOrderData
{
	int price;
	int bidOwnVolume = 0;
	int bidMarketVolume = 0;
	int askOwnVolume = 0;
	int askMarketVolume = 0;
	OrderBookAreaType area = OrderBookAreaType::MID;
	bool isLastPrice = false;
	bool isFreshPrice = false;
	bool isValidPrice = false;
};
Q_DECLARE_METATYPE(LighteningOrderData)
Q_DECLARE_METATYPE(std::shared_ptr<LighteningOrderData>)

enum class LighteningOrderPanelColumnHeader
{
	BID_EXCHANGE_ORDER_VOLUME,
	BID_MARKET_VOLUME,
	PRICE,
	ASK_MARKET_VOLUME,
	ASK_EXCHANGE_ORDER_VOLUME,

	Count
};

class LighteningOrderPanelModel : public QAbstractTableModel
{
	Q_OBJECT

public:
	static LighteningOrderPanelModel& getInstance()
	{
		static LighteningOrderPanelModel instance;
		return instance;
	}
	virtual ~LighteningOrderPanelModel() = default;

	int rowCount(const QModelIndex &parent = QModelIndex()) const override;
	int columnCount(const QModelIndex &parent = QModelIndex()) const override;
	QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
	QVariant headerData(int section, Qt::Orientation orientation, int role = Qt::DisplayRole) const override;

	void setInstrument(std::shared_ptr<InstrumentData> pInstrument);
	void setAutoMid(bool flag_) { _isAutoMid = flag_; }
	void noticeWindowInitialized() { _isWindowInitialized = true; }

public slots:
	void reset();

private:
	LighteningOrderPanelModel(QObject *parent = Q_NULLPTR);
	LighteningOrderPanelModel(LighteningOrderPanelModel & other_) = delete;
	LighteningOrderPanelModel(LighteningOrderPanelModel const& other_) = delete;
	LighteningOrderPanelModel& operator=(LighteningOrderPanelModel const& rhs) = delete;

	static const QMap<LighteningOrderPanelColumnHeader, QString> headerText;

	QVector<std::shared_ptr<LighteningOrderData>> _data;
	QMap<int, std::shared_ptr<LighteningOrderData>> _marketDataMap;
	std::shared_ptr<InstrumentData> _pInstrument;

	int _tickBoxNum = 1;//限定为奇数,不得使bid1、ask1在同一箱中
	int _midPrice;
	bool _isAutoMid = false;
	bool _isMidInitialized = false;
	bool _isWindowInitialized = false;

	QTimer *_refreshTimer = Q_NULLPTR;
};
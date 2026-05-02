#pragma once

#include <QAbstractTableModel>
#include <cms/Connection.h>
#include <cms/Session.h>
#include <cms/MapMessage.h>
#include <cms/MessageListener.h>
#include <memory>

#include "DataTypes.h"

struct PortfolioData
{
	int portfolioId;
	QString portfolioName;
	int isDeleted;

	QString toString()
	{
		QString ret;
		QTextStream ss(&ret);
		ss << "portfolioid" << LEVEL_3_DELIMINATOR << portfolioId << LEVEL_2_DELIMINATOR
			<< "portfolioname" << LEVEL_3_DELIMINATOR << portfolioName;
		return ret;
	}
};
Q_DECLARE_METATYPE(PortfolioData)

enum class PortfolioColumnHeader
{
	PORTFOLIO_ID,
	PORTFOLIO_NAME,

	//Count the total numer of columns
	Count
};

class PortfolioDataModel : public QAbstractTableModel, public cms::MessageListener
{
	Q_OBJECT

public:
	static PortfolioDataModel & getInstance()
	{
		static PortfolioDataModel instance;
		return instance;
	}
	virtual ~PortfolioDataModel() = default;

	int rowCount(const QModelIndex &parent = QModelIndex()) const override;
	int columnCount(const QModelIndex &parent = QModelIndex()) const override;
	QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
	QVariant headerData(int section, Qt::Orientation orientation, int role = Qt::DisplayRole) const override;
	bool setData(const QModelIndex &index, const QVariant &value, int role = Qt::EditRole);
	Qt::ItemFlags flags(const QModelIndex &index) const override;

	bool initializeData();

private:
	PortfolioDataModel(QObject *parent = Q_NULLPTR);
	PortfolioDataModel(PortfolioDataModel & other_) = delete;
	PortfolioDataModel(PortfolioDataModel const& other_) = delete;
	PortfolioDataModel& operator=(PortfolioDataModel const& rhs) = delete;

	void setupMQSession();
	void onMessage(cms::Message const*);
	PortfolioData parseMessage(cms::MapMessage const*);

public:
	const QVector<PortfolioData>& data() { return _data; }
	PortfolioData* getPortfolioById(int portfolioId_) 
	{ 
		return &_data[_dataMap[portfolioId_]]; 
	}
	int getPortfolioIdByName(QString portfolioName_);
	void addPortfolio(QString portfolioName_);

public slots:
	void onDataGet(PortfolioData const& newPortfolio_);

private:
	QVector<PortfolioData> _data;
	QMap<int, int> _dataMap;
	QMap<QString, int> _nameToIdMap;
	bool _isDataInitialized = false;

	static const QMap<PortfolioColumnHeader, QString> headerText;

	std::unique_ptr<cms::Session> _session;
	std::unique_ptr<cms::Destination> _destinationS2C;
	std::unique_ptr<cms::Destination> _destinationC2S;
	std::unique_ptr<cms::MessageProducer> _producer;
	std::unique_ptr<cms::MessageConsumer> _consumer;
};

#include "TradeViewModel.h"
#include <sstream>
#include "functions.h"
#include "DataService.h"
#include "InstrumentDataModel.h"

using namespace Qt;

TradeViewModel::TradeViewModel(QObject *parent)
    : QAbstractTableModel(parent)
{
    connect(&MessageService::getInstance(), SIGNAL(OnRevNewTrade(QString)), this, SLOT(onTradeGet(QString)));
    getTradeList();

	connect(parent, SIGNAL(customContextMenuRequested(const QPoint&)), this, SLOT(OnCustomContextMenuRequested(const QPoint&)));

	m_parent = (QTableView*)parent;
	m_menu = new QMenu();

	QAction* actionAdd = m_menu->addAction("...");
	//connect(actionAdd, SIGNAL(triggered(bool)), this, SLOT(todo()));

}

TradeViewModel::~TradeViewModel()
{
}

const QVector<QString> TradeViewModel::_headers
{
	"TradeID",
	"OrderID",
	"InstrumentID",
	"TradeTime",
	"Long/Short",
	"Open/Close",
	"TradedPrice",
	"VolumeOriginalTotal",
	"VolumeTraded",
	"Comments",
	"StrategyId",
	"PortfolioId"
};

int TradeViewModel::rowCount(const QModelIndex &parent) const
{
    return _data.size();
}
int TradeViewModel::columnCount(const QModelIndex &parent) const
{
    return _headers.size();
}
QVariant TradeViewModel::data(const QModelIndex &index, int role) const
{
    if (role == DisplayRole)
    {
		long long tradetime;
        auto rowData = _data[index.row()];
        switch (index.column())
        {
        case 0:
            return rowData.tradeId;
            break;
        case 1:
            return rowData.orderId;
            break;
        case 2:
            return InstrumentDataModel::getInstance().data()[rowData.instrumentIndex.toInt()].instrumentId;
			//return rowData.instrumentIndex;
            break;
        case 3:
            return QDateTime::fromString(rowData.tradeTime, "yyyyMMddhhmmss").toString("yyyy-MM-dd hh:mm:ss");
			//return QDateTime::fromString(rowData.tradeTime, "yyyyMMddhhmmss");
            break;
        case 4:
            return rowData.bsflag == "0" ? "Long" : "Short";
            break;
        case 5:
            return rowData.offsetflag == "0" ? "Open" : (rowData.offsetflag == "1" ? "Colse" : "ForceClose");
            break;
        case 6:
            return rowData.tradedPrice;
            break;
        case 7:
            return rowData.volumeOriginalTotal;
            break;
        case 8:
            return rowData.volumeTraded;
            break;
        case 9:
            return rowData.comments;
            break;
        case 10:
            return rowData.strategyId;
            break;
        case 11:
            return rowData.portfolioId;
            break;
        default:
            break;
        }

    }
    return QVariant();
}

QVariant TradeViewModel::headerData(int section, Qt::Orientation orientation, int role) const
{
    if (role == DisplayRole)
    {
        if (orientation == Horizontal)
        {
            return _headers[section];
        }
    }
    return QVariant();
}

void TradeViewModel::onTradeGet(QString qs)
{
    std::string msg = qs.toStdString();
    std::vector<std::string> msgfields = split(msg, '|');

	beginInsertRows(QModelIndex(), 0, 0);
    TradeData Trade;
    for (std::string field : msgfields)
    {
        std::string name = field.substr(0, field.find_first_of('='));
        std::string value = field.substr(field.find_first_of('=') + 1);
        QString qsvalue = QString::fromStdString(value);
        if (0 == name.compare("tid"))
        {
            Trade.tradeId = qsvalue;
        }
        else if (0 == name.compare("toid"))
        {
            Trade.orderId = qsvalue;
        }
        else if (0 == name.compare("tiidx"))
        {
            Trade.instrumentIndex = qsvalue;
        }
        else if (0 == name.compare("tttime"))
        {
            Trade.tradeTime = qsvalue;
        }
        else if (0 == name.compare("tbs"))
        {
            Trade.bsflag = qsvalue;
        }
        else if (0 == name.compare("toc"))
        {
            Trade.offsetflag = qsvalue;
        }
        else if (0 == name.compare("ttrpr"))
        {
            Trade.tradedPrice = qsvalue;
        }
        else if (0 == name.compare("volumeOriginalTotal"))
        {
            Trade.volumeOriginalTotal = qsvalue;
        }
        else if (0 == name.compare("tvoltrd"))
        {
            Trade.volumeTraded = qsvalue;
        }
        else if (0 == name.compare("tcmns"))
        {
            Trade.comments = qsvalue;
        }
        else if (0 == name.compare("tsid"))
        {
            Trade.strategyId = qsvalue;
        }
        else if (0 == name.compare("tpid"))
        {
            Trade.portfolioId = qsvalue;
        }
    }

    _data.push_back(Trade);
    endInsertRows();
}

void TradeViewModel::getTradeList()
{
    stringstream ss;
    ss << MessageType::QUERY_TRADES;
    MessageService::getInstance().publish(ss.str());
}

void TradeViewModel::OnCustomContextMenuRequested(const QPoint& pos)
{
	if (m_menu)
	{
		m_menu->exec(QCursor::pos());
	}
}

const QVector<QString>& TradeViewModel::getColumnHeaders()
{
	return _headers;
}


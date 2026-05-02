#include "DataService.h"
#include "MessageService.h"
#include "Functions.h"
#include "TradingPageViewModel.h"

#include <QMessageBox>
#include <QTextStream>

void DataService::initialize()
{
	initializePortfolioData();
}






void DataService::initializePortfolioData()
{
	_portfolioData.clear();
	_portfolioNameMap.clear();
	_isPortfoliosInitialized = false;
	QString message;
	QTextStream ss(&message);
	auto messageService = &MessageService::getInstance();
	_initializePortfolioRequestId = messageService->getRequestId();
	ss << QUERY_ALL_PORTFOLIOS << LEVEL_3_DELIMINATOR << _initializePortfolioRequestId;
	emit initializePhaseChanged("Initializing Portfolios...");
	messageService->publish(message.toStdString());
}

DataService::DataService(QObject *parent)
	: QObject(parent)
{

	connect(&MessageService::getInstance(), &MessageService::portfolioGet, this, &DataService::onPortfolioGet, Qt::QueuedConnection);
	connect(&MessageService::getInstance(), &MessageService::queryAllPortfoliosFinish, this, &DataService::onPortfolioInitializeFinish);

}

DataService::~DataService()
{
}

int DataService::getPortfolioIdByName(QString strategyName_)
{
	if (_portfolioNameMap.contains(strategyName_))
		return _portfolioNameMap.value(strategyName_);
	return -1;
}


void DataService::onPortfolioGet(int requestId_, const std::map<QString, QString> &portfolioData_)
{
	bool bFind = false;
	for (auto &p : _portfolioData)
	{
		if (p.portfolioId == portfolioData_.at("portfolioid").toInt())
		{
			p.portfolioName = portfolioData_.at("portfolioname");
			bFind = true;
		}
	}

	if (!bFind)
	{
		PortfolioDataNew portfolio;
		portfolio.portfolioId = portfolioData_.at("portfolioid").toInt();
		portfolio.portfolioName = portfolioData_.at("portfolioname");
		_portfolioData.push_back(portfolio);
	}
}
void DataService::onPortfolioUpdate(std::map<QString, QString> portfolioData_)
{

}


void DataService::onPortfolioInitializeFinish(int requestId_, RespondResult result_)
{
	if (requestId_ == _initializePortfolioRequestId)
	{
		if (result_ == RespondResult::RESPONSE_SUCCESS)
		{
			for (auto &p : _portfolioData)
			{
				_portfolioNameMap[p.portfolioName] = p.portfolioId;
				_portfolioIdMap[p.portfolioId] = &p;
			}
			_isPortfoliosInitialized = true;
			emit initializeSuccess();
		}
		else if (result_ == RespondResult::RESPONSE_FAILURE)
		{
			emit initializeFailed("Initlize portfolios failed. Server not ready");
		}
		else
		{
			emit initializeFailed("Initlize portfolios failed. Error occured");
		}
	}
}



QString DataService::transExchangeId(ExchangeId exchid)
{
	QString exchName;
	switch (exchid)
	{
	case ExchangeId::EXCHANGE_UNINITIALIZED:
		exchName = "UNINITIALIZED";
		break;
	case ExchangeId::UNKNOWN_EXCHANGE:
		exchName = "UNKNOWN";
		break;
	case ExchangeId::SSE:
		exchName = "SSE";
		break;
	case ExchangeId::SZSE:
		exchName = "SZSE";
		break;
	case ExchangeId::CFFEX:
		exchName = "CFFEX";
		break;
	case ExchangeId::SHFE:
		exchName = "SHFE";
		break;
	case ExchangeId::DCE:
		exchName = "DCE";
		break;
	case ExchangeId::CZCE:
		exchName = "CZCE";
		break;
	default:
		break;
	}
	return exchName;
}

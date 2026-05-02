#include <chrono>
#include <sstream>
#include <iostream>
#include <string.h>
#include "getTrendAnalysis.h"
#include "QuoteService.h"
#include "../InstrumentManager.h"
#include "MarketDataService.h"
#include <deque>


using namespace std;


getTrendAnalysis::getTrendAnalysis(int id_, PriceSuggestor priceSuggester_, int portfolioId_,
		StrategyTypeId strategyTypeId_, bool isAlive_, StrategyStatus strategyStatus_, std::string const& parameters_,
		std::set<int> const& appliedInstruments_, std::string const& comments_, int level_, bool isQuotingStrategy_,
		bool useQuoteService_, bool isQuoteDeleteRequired_,
		MessagingService* pMessagingService_) :
	Strategy(id_, priceSuggester_, portfolioId_, strategyTypeId_, isAlive_, strategyStatus_, parameters_, appliedInstruments_, comments_, level_,
		isQuotingStrategy_, useQuoteService_, isQuoteDeleteRequired_, pMessagingService_)
{
	setParameters(parameters_);
	_parameterNameList.clear();
	_parameterNameList.push_back("Volume Level");
	_parameterNameList.push_back("Liquid Level");
	_parameterNameList.push_back("Observing Frequency (ms)");
}

std::string getTrendAnalysis::getParameters() const
{
	stringstream ss;
	ss << volumelevel << _delimeter << liquidlevel << _delimeter << deltat;
	return ss.str();
}

bool getTrendAnalysis::initStrategyJobs()
{
	try
	{
		Instrument* instruments = InstrumentManager::getInstance().getInstruments();
		for (auto index : _appliedInstruments)
		{
			orderbook orderbook;
			orderbook.pInstrument = &instruments[index];

			/*orderbook.pInstrument->suggestedBidPrice[_level] = orderbook.pInstrument->bid1PriceOnMarket;
			orderbook.pInstrument->suggestedAskPrice[_level] = orderbook.pInstrument->ask1PriceOnMarket;*/
			orderbook.trend = Status::NoTrend;

			//判断价内价外 分配固定参数K至各个合约
			switch (orderbook.pInstrument->isCall)
			{
			case CallPutType::CALL:
				
				orderbook.K = 250;
				
				break;
			case CallPutType::PUT:

				orderbook.K = 200;

				break;

			default:
				break;
			}
			orderbook.DataRecordTime = chrono::steady_clock::now();
			orderbook.InTrendTime = chrono::steady_clock::now();
			_orderbookMap[index] = orderbook;
		}
		return Strategy::initStrategyJobs();
		LOG4CPLUS_INFO(_logger, "getTrend Initialized");
	}
	catch (...)
	{
		LOG4CPLUS_ERROR(_logger, "getTrend Initializing Failed");
		return false;
	}
}

void getTrendAnalysis::setParameters(std::string const& paramStr_)
{
	try
	{
		stringstream ss;
		ss.str(paramStr_);
		string value;
		getline(ss, value, _delimeter);
		volumelevel = stod(value);
		getline(ss, value, _delimeter);
		liquidlevel = stod(value);
		getline(ss, value, _delimeter);
		deltat = stoi(value);
		LOG4CPLUS_INFO(_logger, "getTrend Parameter Settting Done");
	}
	catch (exception const& e)
	{
		LOG4CPLUS_ERROR(_logger, "getTrend Bugs in Parameters Setting" << e.what());
	}
	catch (...)
	{
		LOG4CPLUS_ERROR(_logger, "getTrend Bugs in Parameters Setting: Unknown Reason");
	}
}

//int getTrendAnalysis::BSvolume(tickData thistick, tickData lasttick)
//{
//	if ((thistick.amount - lasttick.amount) / (thistick.volume - lasttick.volume)<(lasttick.bid1+lasttick.ask1)*0.5)
//		//成交均价与上一时刻的中间价比较
//	{
//		return -(thistick.volume - lasttick.volume);
//	}
//	else
//	{
//		return (thistick.volume - lasttick.volume);
//	}
//}

//用LAST PRICE判断主动成交 主买为正 主卖为负
int getTrendAnalysis::BSvolume(tickData thistick, tickData lasttick)
{
	if (thistick.lastPrice >= lasttick.ask1)
		//有成交
	{
		return (thistick.marketVolume - lasttick.marketVolume);
	}
	else if (thistick.lastPrice <= lasttick.bid1)
	{
		return -(thistick.marketVolume - lasttick.marketVolume);
	}
	else
	{
		return 0;
	}
}


double getTrendAnalysis::buyliquidity3(tickData thistick,int K)
{
	int buycost = 0;
	if (K > thistick.av1)
	{
		if (K > thistick.av1 + thistick.av2)
		{
			buycost = thistick.av1*(thistick.ask1-thistick.bid1) + thistick.av2*(thistick.ask2 - thistick.bid1) + (K - thistick.av1 - thistick.av2)*(thistick.ask3 - thistick.bid1);

		}
		else
		{
			buycost = thistick.av1*(thistick.ask1 - thistick.bid1) + (K - thistick.av1)*(thistick.ask2 - thistick.bid1);
		}
	}
	else 
	{
		buycost=K* (thistick.ask1 - thistick.bid1);
	}
	return buycost;
}

double getTrendAnalysis::sellliquidity3(tickData thistick, int K)
{
	int sellcost = 0;
	if (K > thistick.bv1)
	{
		if (K > thistick.bv1 + thistick.bv2)
		{
			sellcost = thistick.bv1*(thistick.ask1 - thistick.bid1) + thistick.bv2*(thistick.ask1 - thistick.bid2) + (K - thistick.bv1 - thistick.bv2)*(thistick.ask1 - thistick.bid3);
		}
		else
		{
			sellcost = thistick.bv1*(thistick.ask1 - thistick.bid1) + (K - thistick.bv1)*(thistick.ask1 - thistick.bid2);
		}
	}
	else
	{
		sellcost = K * (thistick.ask1 - thistick.bid1);
	}
	return sellcost;
}



//输入histData为deque
double getTrendAnalysis::volumeIndex(deque<tickData> histData)
{
	double bminuss = 0;
	double bpluss = 0.0;
	for (deque<tickData>::iterator i = histData.begin(); i != histData.end(); ++i)
	{
		bminuss += (*i).volume;
		bpluss += abs((*i).volume);
	}
	if (bpluss >= 10)
		//确保足够量的成交 10手*DOUBLE_MULTIPLIER
	{
		return bminuss / bpluss;
	}
	else
	{
		return 0.0;
	}
}

//输入histData为deque
double getTrendAnalysis::liquidIndex(deque<tickData> histData)
{
	double bminuss = 0;
	double bpluss = 0;
	for (deque<tickData>::iterator i = histData.begin(); i != histData.end(); ++i)
	{
		bminuss += ((*i).buyliquidity - (*i).sellliquidity);
		bpluss += ((*i).buyliquidity + (*i).sellliquidity);
	}
	if (bpluss == 0) { return 0.0; }
	return (double)bminuss / bpluss;
}

void getTrendAnalysis::strategyMain()
{


	try
	{
		for (auto index : _appliedInstruments)
		{
			auto& orderbook = _orderbookMap[index];
			auto& instrument = *(orderbook.pInstrument);
			auto& tradeFeeds = _tradeFeedByInstrument[index];

			

			auto timeNow = chrono::steady_clock::now();
			/*LOG4CPLUS_INFO(_logger, "Contract" << instrument.instrumentId << "duration since store time is " 
				<< 1000 * chrono::duration_cast<chrono::microseconds>(timeNow - orderbook.DataRecordTime).count()*chrono::microseconds::period::num / chrono::microseconds::period::den << "ms");*/
			if ((double)1000 * chrono::duration_cast<chrono::microseconds>(timeNow - orderbook.DataRecordTime).count()*chrono::microseconds::period::num / chrono::microseconds::period::den > deltat)
			{
				tickData thistick;

				thistick.bid1 = instrument.bid1PriceOnMarket;
				thistick.ask1 = instrument.ask1PriceOnMarket;
				thistick.bid2 = instrument.bid2PriceOnMarket;
				thistick.ask2 = instrument.ask2PriceOnMarket;
				thistick.bid3 = instrument.bid3PriceOnMarket;
				thistick.ask3 = instrument.ask3PriceOnMarket;
				thistick.bv1 = instrument.bid1VolumeOnMarket;
				thistick.av1 = instrument.ask1VolumeOnMarket;
				thistick.bv2 = instrument.bid2VolumeOnMarket;
				thistick.av2 = instrument.ask2VolumeOnMarket;
				thistick.bv3 = instrument.bid3VolumeOnMarket;
				thistick.av3 = instrument.ask3VolumeOnMarket;
				thistick.marketVolume = instrument.marketVolume;
				//暂时考虑通过成交平均价来判断
				/*thistick.amount = instrument.amountOnMarket;*/
				thistick.lastPrice = instrument.lastPriceOnMarket;

				if (orderbook.histData.size() == 0) 
				{ 
					(orderbook.histData).push_back(thistick); 
					continue;
				}

				tickData lasttick = (orderbook.histData).back();
				/*if (thistick.lastPrice >= lasttick.ask1)
				{
					thistick.volume = thistick.marketVolume - lasttick.marketVolume;
				}
				else if (thistick.lastPrice <= lasttick.bid1)
				{
					thistick.volume = -(thistick.marketVolume - lasttick.marketVolume);
				}
				else
				{
					thistick.volume = 0;
				}*/

				int _tradedVolume = 0;
				while (!tradeFeeds.empty())
				{
					Trade& trade = tradeFeeds.front();
					if (trade.longShort==LongShort::LONG_){ _tradedVolume -= trade.volumeTraded; }
					else if (trade.longShort == LongShort::SHORT_) { _tradedVolume += trade.volumeTraded; }
					LOG4CPLUS_INFO(_logger, "Contract" << trade.instrumentId << "chengjiao volume = "<<trade.volumeTraded<<" trade price = "<<trade.tradedPrice);
					tradeFeeds.pop();
				}


				thistick.volume = BSvolume(thistick, lasttick)+ _tradedVolume;
				//主动成交量：大于零为主动买，小于零为主动卖
				thistick.buyliquidity = buyliquidity3(thistick, orderbook.K);
				//需用到3档行情
				thistick.sellliquidity = sellliquidity3(thistick, orderbook.K);
				//需用到3档行情
				//将计算好的volume、liquid一并存入orderbook.histData
				(orderbook.histData).push_back(thistick);
				//删除首个行情

				orderbook.DataRecordTime = chrono::steady_clock::now();//更新行情存储时间
				/*LOG4CPLUS_INFO(_logger, "Contract" << instrument.instrumentId << "Stroe Data Done");*/
				if (orderbook.histData.size() > 5)
				{
					(orderbook.histData).pop_front();//到达区间宽度，删除首个行情
					LOG4CPLUS_INFO(_logger, "Contract" << instrument.instrumentId << "Delete Data Done");
					LOG4CPLUS_INFO(_logger, "Contract" << instrument.instrumentId << "Index Computed volume:"<< (orderbook.histData).back().volume<<" buyliquidity:"<< (orderbook.histData).back().buyliquidity<< " sellliquidity:" << (orderbook.histData).back().sellliquidity <<"tradedVolume:"<<_tradedVolume);
					LOG4CPLUS_INFO(_logger, "Contract" << instrument.instrumentId << "Suggested Price: Bid="<< instrument.suggestedBidPrice[_level].value_or(-1) <<" Ask="<< instrument.suggestedAskPrice[_level].value_or(-1));
					Risk& risk = _riskMapCache[instrument.instrumentId];
					switch (orderbook.trend)
					{

						case Status::NoTrend:
							LOG4CPLUS_DEBUG(_logger, instrument.instrumentName << _delimeter << "NoTrend" << _delimeter << risk.skewCashDelta << _delimeter << risk.vega << _delimeter << risk.theoreticalTradingPnL);
							break;
						case Status::Up:
							LOG4CPLUS_DEBUG(_logger, instrument.instrumentName << _delimeter << "UpTrend" << _delimeter << risk.skewCashDelta << _delimeter << risk.vega << _delimeter << risk.theoreticalTradingPnL);
							break;
						case Status::Down:
							LOG4CPLUS_DEBUG(_logger, instrument.instrumentName << _delimeter << "DownTrend" << _delimeter << risk.skewCashDelta << _delimeter << risk.vega << _delimeter << risk.theoreticalTradingPnL);
							break;
					}
				}
			}
				
			
			//使用histData中的数据计算volumeIndex和liquidIndex
			double volumeindex;
			volumeindex = volumeIndex(orderbook.histData);
			double liquidindex;
			liquidindex = liquidIndex(orderbook.histData);//此处对历史区间整体计算
			
			

			if (volumeindex > volumelevel && liquidindex > liquidlevel)
			{
				//上涨信号
				if (orderbook.trend != Status::Down)
				{
					orderbook.trend = Status::Up;
					orderbook.InTrendTime = chrono::steady_clock::now();

				}
				else
				{
					orderbook.trend = Status::NoTrend;
				}
				
			}
			else if (volumeindex < -volumelevel && liquidindex < -liquidlevel)
			{
				//下跌信号
				if (orderbook.trend != Status::Up)
				{
					orderbook.trend = Status::Down;
					orderbook.InTrendTime = chrono::steady_clock::now();
				}
				else
				{
					orderbook.trend = Status::NoTrend;
				}
			}
			else
			{
				if ((double)chrono::duration_cast<chrono::microseconds>(chrono::steady_clock::now() - orderbook.InTrendTime).count()*chrono::microseconds::period::num / chrono::microseconds::period::den > 10)
				{
					//无信号
					orderbook.trend = Status::NoTrend;
					/*LOG4CPLUS_INFO(_logger, "Contract" << instrument.instrumentId << "Back To No Trend");*/
				}
				else
				{
					/*LOG4CPLUS_INFO(_logger, "Contract" << instrument.instrumentId << "No Trend");*/
				}
			}
			//具体报价策略 无趋势时简单follow 有趋势时单边后撤
			int64_t bidPrice = 0;
			int64_t askPrice = 0;
			//int64_t spread;
			double volatilityAdjustment = instrument.volatilityAdjustment / (double)DOUBLE_MULTIPLIER;
			double vega = instrument.vega / (double)DOUBLE_MULTIPLIER;
			int64_t priceAdjustment = volatilityAdjustment * vega * 100;
			switch (orderbook.trend)
			{
				case Status::NoTrend:
					//无趋势，跟随市场一档报价；如果一档他人报单量小于volumeLimit，则报一档后一tick
					/*if (instrument.bid1PriceOnMarket == instrument.bidOrderPrice[_level] && instrument.bid1VolumeOnMarket - instrument.bidVolume[_level] < volumeLimit)*/
					
					bidPrice = max<int64_t>((min<int64_t>(instrument.theoreticalPrice-1, instrument.ask1PriceOnMarket - 1) + priceAdjustment), instrument.lowerLimit.load());
					/*if (min<int64_t>(instrument.theoreticalPrice-1, instrument.ask1PriceOnMarket - 1)==instrument.theoreticalPrice-1)
					{
						LOG4CPLUS_DEBUG(_logger, "Contract:" << instrument.instrumentId << " theoreticalPrice = "<<instrument.theoreticalPrice);
					}
					if (bidPrice==1)
					{
						LOG4CPLUS_DEBUG(_logger, "Contract:" << instrument.instrumentId << " theoreticalPrice = "<<instrument.theoreticalPrice<<" ask1 = "<<instrument.ask1PriceOnMarket<<" min = "<<min<int64_t>(instrument.theoreticalPrice-1, instrument.ask1PriceOnMarket - 1));
					}*/
					
					/*if (instrument.ask1PriceOnMarket == instrument.askOrderPrice[_level] && instrument.ask1VolumeOnMarket - instrument.askVolume[_level] < volumeLimit)*/
					
					
					askPrice = min<int64_t>((max<int64_t>(instrument.theoreticalPrice+1, instrument.bid1PriceOnMarket + 1) + priceAdjustment), instrument.upperLimit.load());
					
					
					if (bidPrice >= askPrice)
					{
						/*LOG4CPLUS_DEBUG(_logger, "Contract:" << instrument.instrumentId << " wrong data");*/
						break;
					}
					
					if (bidPrice >= instrument.suggestedAskPrice[_level])
					{
						/*LOG4CPLUS_INFO(_logger, "Contract:" << instrument.instrumentId << " NoTrend Change Suggested Price: bid from " << instrument.suggestedBidPrice[_level] << " to " << bidPrice << " ask from " << instrument.suggestedAskPrice[_level] << " to " << askPrice);*/
						instrument.suggestedAskPrice[_level] = askPrice;
						instrument.suggestedBidPrice[_level] = bidPrice;
					}
					else
					{
						/*LOG4CPLUS_INFO(_logger, "Contract:" << instrument.instrumentId << " NoTrend Change Suggested Price: bid from " << instrument.suggestedBidPrice[_level] << " to " << bidPrice << " ask from " << instrument.suggestedAskPrice[_level] << " to " << askPrice);*/
						instrument.suggestedBidPrice[_level] = bidPrice;
						instrument.suggestedAskPrice[_level] = askPrice;
					}
					
					//LOG4CPLUS_INFO(_logger, "Contract:" << instrument.instrumentId << "Case: No Trend since volumeindex = " << volumeindex<< " liquidindex = "<<liquidindex);
					break;
				case Status::Up:
					//短期上涨趋势，买价跟随市场买一，卖价撤离至买价+spread
					bidPrice = max<int64_t>((min<int64_t>(instrument.theoreticalPrice-1, instrument.ask1PriceOnMarket - 1) + priceAdjustment), instrument.lowerLimit.load());
					//spread = getSpreadByBid(bidPrice);
					askPrice = min<int64_t>((instrument.ask5PriceOnMarket + priceAdjustment), instrument.upperLimit.load());
					/*if (!instrument.suggestedBidPrice[_level] == bidPrice) { instrument.suggestedBidPrice[_level] = bidPrice; }
					if (!instrument.suggestedAskPrice[_level] == askPrice) { instrument.suggestedAskPrice[_level] = askPrice; }*/
					if (bidPrice >= askPrice) 
					{ 
						/*LOG4CPLUS_DEBUG(_logger, "Contract:" << instrument.instrumentId << " wrong data");*/
						break; 
					}
					
					if (bidPrice >= instrument.suggestedAskPrice[_level])
					{
						/*LOG4CPLUS_INFO(_logger, "Contract:" << instrument.instrumentId << " UpTrend Change Suggested Price: bid from " << instrument.suggestedBidPrice[_level] << " to " << bidPrice << " ask from " << instrument.suggestedAskPrice[_level] << " to " << askPrice);*/
						instrument.suggestedAskPrice[_level] = askPrice;
						instrument.suggestedBidPrice[_level] = bidPrice;
					}
					else
					{
						/*LOG4CPLUS_INFO(_logger, "Contract:" << instrument.instrumentId << " UpTrend Change Suggested Price: bid from " << instrument.suggestedBidPrice[_level] << " to " << bidPrice << " ask from " << instrument.suggestedAskPrice[_level] << " to " << askPrice);*/
						instrument.suggestedBidPrice[_level] = bidPrice;
						instrument.suggestedAskPrice[_level] = askPrice;
					}
					
					
					break;
				case Status::Down:
					//短期下跌趋势，卖价跟随市场卖一，买价撤离至卖价-spread
					askPrice = min<int64_t>((max<int64_t>(instrument.theoreticalPrice+1, instrument.bid1PriceOnMarket + 1) + priceAdjustment), instrument.upperLimit.load());
					//spread = getSpreadByAsk(askPrice);
					bidPrice = max<int64_t>((instrument.bid5PriceOnMarket + priceAdjustment), instrument.lowerLimit.load());
					if (bidPrice >= askPrice)
					{
						/*LOG4CPLUS_DEBUG(_logger, "Contract:" << instrument.instrumentId << " wrong data");*/
						break;
					}
					/*if (!instrument.suggestedBidPrice[_level] == bidPrice) { instrument.suggestedBidPrice[_level] = bidPrice; }
					if (!instrument.suggestedAskPrice[_level] == askPrice) { instrument.suggestedAskPrice[_level] = askPrice; }*/
					
					if (bidPrice >= instrument.suggestedAskPrice[_level])
					{
						/*LOG4CPLUS_INFO(_logger, "Contract:" << instrument.instrumentId << " DownTrend Change Suggested Price: bid from " << instrument.suggestedBidPrice[_level] << " to " << bidPrice << " ask from " << instrument.suggestedAskPrice[_level] << " to " << askPrice);*/
						instrument.suggestedAskPrice[_level] = askPrice;
						instrument.suggestedBidPrice[_level] = bidPrice;
					}
					else
					{
						/*LOG4CPLUS_INFO(_logger, "Contract:" << instrument.instrumentId << " DownTrend Change Suggested Price: bid from " << instrument.suggestedBidPrice[_level] << " to " << bidPrice << " ask from " << instrument.suggestedAskPrice[_level] << " to " << askPrice);*/
						instrument.suggestedBidPrice[_level] = bidPrice;
						instrument.suggestedAskPrice[_level] = askPrice;
					}
					break;
			}
		}
	}
	catch (std::exception const& e)
	{
		LOG4CPLUS_ERROR(_logger, "Exception When Strategy Running=" << e.what());
	}
	catch (char const *e)
	{
		LOG4CPLUS_ERROR(_logger, "Exception When Strategy Running=" << e);
	}
	catch (int e)
	{
		LOG4CPLUS_ERROR(_logger, "Exception When Strategy Running=" << e);
	}
	catch (...)
	{
		LOG4CPLUS_ERROR(_logger, "Exception When Strategy Running= No Reason.");
	}
}




//获取最大价差函数
int getTrendAnalysis::getSpreadByBid(int bidPrice_)
{
	if (bidPrice_ <= 0.01*DOUBLE_MULTIPLIER)
	{
		return 0.005*DOUBLE_MULTIPLIER;
	}
	else
	{
		return 0.10*bidPrice_*DOUBLE_MULTIPLIER;
	}
}

int getTrendAnalysis::getSpreadByAsk(int askPrice_)
{
	if (askPrice_*0.91 <= 0.01*DOUBLE_MULTIPLIER)
	{
		return 0.005*DOUBLE_MULTIPLIER;
	}
	else
	{
		return 0.091*askPrice_*DOUBLE_MULTIPLIER;
	}
}

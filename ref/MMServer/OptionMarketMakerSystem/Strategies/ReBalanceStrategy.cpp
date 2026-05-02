#include <sstream>
#include <algorithm>
#include <vector>
#include <cmath>
#include <string>
#include "../RiskService.h"
#include "ReBalanceStrategy.h"
#include "../InstrumentManager.h"
#include "../OptionPricingUtility.h"
#include "../OptionSyntheticConsolidator.h"

using namespace std;
using namespace std::chrono;

ReBalanceStrategy::ReBalanceStrategy(int id_, PriceSuggestor priceSuggester_, int portfolioId_,
	StrategyTypeId strategyTypeId_, bool isAlive_, StrategyStatus strategyStatus_, std::string const& parameters_,
	std::set<int> const& appliedInstruments_, std::string const& comments_, int level_, bool isQuotingStrategy_, bool useQuoteService_,
	bool isQuoteDeleteRequired_, MessagingService* pMessagingService_) :
	Strategy(id_, priceSuggester_, portfolioId_, strategyTypeId_, isAlive_, strategyStatus_, parameters_, appliedInstruments_, comments_, level_,
		isQuotingStrategy_, useQuoteService_, isQuoteDeleteRequired_, pMessagingService_)
{
	setParameters(parameters_);
	_parameterNameList.clear();
	_parameterNameList.push_back("Vega Baseline");
	_parameterNameList.push_back("Vega Threshold");
	_parameterNameList.push_back("Delta Baseline");
	_parameterNameList.push_back("Delta Threshold");
	_parameterNameList.push_back("Reaction Time Delay(ms)");
	_parameterNameList.push_back("Reset Time Delay(ms)");
	_parameterNameList.push_back("Max Retries");
	_parameterNameList.push_back("Max Volume");
	_parameterNameList.push_back("Order Match Condition");
	_parameterNameList.push_back("Vega Filter");
	_parameterNameList.push_back("Max Hedge Level");
}

string ReBalanceStrategy::getParameters() const
{
	stringstream ss;
	ss << _vegaBaseline << _delimeter << _vegaThreshold << _delimeter << _deltaBaseline << _delimeter << _deltaThreshold
		<< _delimeter << _timeDelay << _delimeter << _replayDelay << _delimeter << _maxRetries << _delimeter << _maxAvailableVolume
		<< _delimeter << _defaultMatchCondition << _delimeter << _vegaFilter << _delimeter << _maxHedgeLevel;
	return ss.str();
}

void ReBalanceStrategy::setParameters(string const& paramStr_)
{
	try
	{
		stringstream ss;
		ss.str(paramStr_);
		string value;

		if (!ss) return;
		getline(ss, value, _delimeter);
		_vegaBaseline = stod(value);

		if (!ss) return;
		getline(ss, value, _delimeter);
		_vegaThreshold = stod(value);

		if (!ss) return;
		getline(ss, value, _delimeter);
		_deltaBaseline = stod(value);

		if (!ss) return;
		getline(ss, value, _delimeter);
		_deltaThreshold = stod(value);

		if (!ss) return;
		getline(ss, value, _delimeter);
		_timeDelay = stoi(value);

		if (!ss) return;
		getline(ss, value, _delimeter);
		_replayDelay = stoi(value);

		if (!ss) return;
		getline(ss, value, _delimeter);
		_maxRetries = stoi(value);

		if (!ss) return;
		getline(ss, value, _delimeter);
		_maxAvailableVolume = stoi(value);

		if (!ss) return;
		getline(ss, value, _delimeter);
		_defaultMatchCondition = (MatchCondition)stoi(value);

		if (!ss) return;
		getline(ss, value, _delimeter);
		_vegaFilter = stod(value);

		if (!ss) return;
		getline(ss, value, _delimeter);
		_maxHedgeLevel = stoi(value);

		LOG4CPLUS_DEBUG(_logger, "读取参数成功！");
	}
	catch (exception const& e)
	{
		LOG4CPLUS_ERROR(_logger, "读取参数时出错:" << e.what());
	}
	catch (...)
	{
		LOG4CPLUS_ERROR(_logger, "读取参数时出错:无");
	}
}

void ReBalanceStrategy::strategyMain()
{
	try
	{
		double totaldelta = 0.0;
		double totalvega = 0.0;
		for (auto& pair : _riskMapCache)
		{
			int index = hashInstrumentId(pair.first);
			if (_appliedInstruments.find(index) != _appliedInstruments.end())
			{
				auto& risk = pair.second;
				totaldelta += risk.skewCashDelta;
				totalvega += risk.vega;
			}
		}
		_totalDelta = totaldelta;
		_totalVega = totalvega;

		doDeltaPart();
		doVegaPart();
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

void ReBalanceStrategy::doDeltaPart()
{
	auto instruments = InstrumentManager::getInstance().getInstruments();

	if (_nowLeg.putFailFlag && !_nowLeg.putFinishFlag)
	{
		if (_orderFeedsByInternalOrderId.find(_nowLeg.putOrderId) != _orderFeedsByInternalOrderId.end())
		{
			auto& order = _orderFeedsByInternalOrderId[_nowLeg.putOrderId];
			if (order.orderStatus == INSERT_FAILED)
			{
				LOG4CPLUS_INFO(_logger, "收到put单插入失败回报，重下，orderId：" << _lastInternalOrderIdVega);
				int internalOrderIdPut = orderIdGenerator++;
				if (_nowLeg.longDelta)
				{
					if (retries < _maxRetries)
					{
						++retries;
						sendOrder(_nowLeg.putIndex, instruments[_nowLeg.putIndex].bid1PriceOnMarket, _nowLeg.volume, SHORT_, _nowLeg.putIsClose, instruments[_nowLeg.putIndex].exchangeId, LIMIT, _defaultMatchCondition, internalOrderIdPut);
						_nowLeg.putOrderId = internalOrderIdPut;
						return;
					}
					else
					{
						retries = 0;
						++_lastOrderCostNumDelta;
						_nowLeg.callFinishFlag = _nowLeg.putFinishFlag = true;
					}
				}
				else
				{
					if (retries < _maxRetries)
					{
						++retries;
						sendOrder(_nowLeg.putIndex, instruments[_nowLeg.putIndex].ask1PriceOnMarket, _nowLeg.volume, LONG_, _nowLeg.putIsClose, instruments[_nowLeg.putIndex].exchangeId, LIMIT, _defaultMatchCondition, internalOrderIdPut);
						_nowLeg.putOrderId = internalOrderIdPut;
						return;
					}
					else
					{
						retries = 0;
						++_lastOrderCostNumDelta;
						_nowLeg.callFinishFlag = _nowLeg.putFinishFlag = true;
					}
				}
			}
			else
			{
				_nowLeg.putFailFlag = false;
			}
		}
		else
		{
			return;
		}
	}
	if (_nowLeg.callFailFlag && !_nowLeg.callFinishFlag)
	{
		if (_orderFeedsByInternalOrderId.find(_nowLeg.callOrderId) != _orderFeedsByInternalOrderId.end())
		{
			auto& order = _orderFeedsByInternalOrderId[_nowLeg.callOrderId];
			if (order.orderStatus == INSERT_FAILED)
			{
				LOG4CPLUS_INFO(_logger, "收到call单或现货单插入失败回报，重下，orderId：" << _lastInternalOrderIdVega);
				int internalOrderIdCall = orderIdGenerator++;
				if (_nowLeg.longDelta)
				{
					if (retries < _maxRetries)
					{
						++retries;
						sendOrder(_nowLeg.callIndex, instruments[_nowLeg.callIndex].ask1PriceOnMarket, _nowLeg.volume, LONG_, _nowLeg.callIsClose, instruments[_nowLeg.callIndex].exchangeId, LIMIT, _defaultMatchCondition, internalOrderIdCall);
						_nowLeg.callOrderId = internalOrderIdCall;
						return;
					}
					else
					{
						retries = 0;
						++_lastOrderCostNumDelta;
						_nowLeg.callFinishFlag = _nowLeg.putFinishFlag = true;
					}
				}
				else
				{
					if (retries < _maxRetries)
					{
						++retries;
						sendOrder(_nowLeg.callIndex, instruments[_nowLeg.callIndex].bid1PriceOnMarket, _nowLeg.volume, SHORT_, _nowLeg.callIsClose, instruments[_nowLeg.callIndex].exchangeId, LIMIT, _defaultMatchCondition, internalOrderIdCall);
						_nowLeg.callOrderId = internalOrderIdCall;
						return;
					}
					else
					{
						retries = 0;
						++_lastOrderCostNumDelta;
						_nowLeg.callFinishFlag = _nowLeg.putFinishFlag = true;
					}
				}
			}
			else
			{
				_nowLeg.callFailFlag = false;
			}
		}
		else
		{
			return;
		}
	}

	if (!_nowLeg.putFinishFlag)
	{
		if (_orderFeedsByInternalOrderId.find(_nowLeg.putOrderId) != _orderFeedsByInternalOrderId.end())
		{
			auto& order = _orderFeedsByInternalOrderId[_nowLeg.putOrderId];
			auto index = hashInstrumentId(order.instrumentId);
			if (_tradeFeedByInstrument.find(index) != _tradeFeedByInstrument.end())
			{
				auto& trade = _tradeFeedByInstrument[hashInstrumentId(order.instrumentId)].back();
				if (trade.internalOrderId == _nowLeg.putOrderId)
				{
					_nowLeg.putFinishFlag = true;
					LOG4CPLUS_INFO(_logger, "收到put单成交回报，orderId：" << _nowLeg.putOrderId << "，成交量：" << trade.volumeTraded);
					return;
				}
			}
			if (order.orderStatus >= INSERT_FAILED)
			{
				_nowLeg.putFinishFlag = true;
				LOG4CPLUS_INFO(_logger, "收到put单状态回报，orderId：" << _nowLeg.putOrderId << "，状态：" << ORDER_STATUS[order.orderStatus]);
				return;
			}
		}
	}
	if (!_nowLeg.callFinishFlag)
	{
		if (_orderFeedsByInternalOrderId.find(_nowLeg.callOrderId) != _orderFeedsByInternalOrderId.end())
		{
			auto& order = _orderFeedsByInternalOrderId[_nowLeg.callOrderId];
			auto index = hashInstrumentId(order.instrumentId);
			if (_tradeFeedByInstrument.find(index) != _tradeFeedByInstrument.end())
			{
				auto& trade = _tradeFeedByInstrument[hashInstrumentId(order.instrumentId)].back();
				if (trade.internalOrderId == _nowLeg.callOrderId)
				{
					_nowLeg.callFinishFlag = true;
					LOG4CPLUS_INFO(_logger, "收到call单或现货单成交回报，orderId：" << _nowLeg.callOrderId << "，成交量：" << trade.volumeTraded);
					return;
				}
			}
			if (order.orderStatus >= INSERT_FAILED)
			{
				_nowLeg.callFinishFlag = true;
				LOG4CPLUS_INFO(_logger, "收到call单或现货单状态回报，orderId：" << _nowLeg.callOrderId << "，状态：" << ORDER_STATUS[order.orderStatus]);
				return;
			}
		}
	}

	//既有订单未全部处理
	if (!(_nowLeg.putFinishFlag && _nowLeg.callFinishFlag))
	{
		//LOG4CPLUS_DEBUG(_logger, "delta还有没回报单");
		return;
	}

	//平delta
	if (_totalDelta > _deltaBaseline + _deltaThreshold)
	{
		if (overDelta <= 0)
		{
			_overDeltaStartTime = steady_clock::now();
			overDelta = 1;
		}
		else
		{
			auto nowTime = steady_clock::now();
			if (duration_cast<milliseconds>(nowTime - _overDeltaStartTime).count() >= _timeDelay)
			{
				LOG4CPLUS_INFO(_logger, "触发再平衡！delta值为：" << _totalDelta << ",delta阈值为：" << _deltaBaseline - _deltaThreshold << "->" << _deltaBaseline + _deltaThreshold);
				reBalanceDelta(_deltaBaseline + _deltaThreshold - _totalDelta);
			}
		}
}
	else if(_totalDelta < _deltaBaseline - _deltaThreshold)
	{
		if (overDelta >= 0)
		{
			_overDeltaStartTime = steady_clock::now();
			overDelta = -1;
		}
		else
		{
			auto nowTime = steady_clock::now();
			if (duration_cast<milliseconds>(nowTime - _overDeltaStartTime).count() >= _timeDelay)
			{
				LOG4CPLUS_INFO(_logger, "触发再平衡！delta值为：" << _totalDelta << ",delta阈值为：" << _deltaBaseline - _deltaThreshold << "->" << _deltaBaseline + _deltaThreshold);
				reBalanceDelta(_deltaBaseline - _deltaThreshold - _totalDelta);
			}
		}
	}
	else
	{
		overDelta = 0;
	}
}

void ReBalanceStrategy::doVegaPart()
{
	if (_lastOrderInsertedFlagVega == false)
	{
		if (_orderFeedsByInternalOrderId.find(_lastInternalOrderIdVega) != _orderFeedsByInternalOrderId.end())
		{
			auto& order = _orderFeedsByInternalOrderId[_lastInternalOrderIdVega];
			if (order.orderStatus == INSERT_FAILED)
			{
				LOG4CPLUS_INFO(_logger, "收到插入失败回报，移到下一顺位，orderId：" << _lastInternalOrderIdVega);
				++_lastOrderCostNumVega;
                assert(_lastOrderCostNumDelta >= 0);
				if (static_cast<size_t>(_lastOrderCostNumVega) >= _costPerVegaList.size())
				{
					_lastOrderInsertedFlagVega = true;
					_lastOrderCostNumVega = 0;
				}
			}
			else
			{
				_lastOrderInsertedFlagVega = true;
				_lastOrderCostNumVega = 0;
			}
		}
		else
		{
			return;
		}
	}

	if (_lastOrderInsertedFlagVega == true)
	{
		//检查已下订单状态
		for (auto& orderId : _orderIdSentVega)
		{
			if (_orderFeedsByInternalOrderId.find(orderId) != _orderFeedsByInternalOrderId.end())
			{
				auto& order = _orderFeedsByInternalOrderId[orderId];
				auto index = hashInstrumentId(order.instrumentId);
				if (_tradeFeedByInstrument.find(index) != _tradeFeedByInstrument.end())
				{
					auto& trade = _tradeFeedByInstrument[hashInstrumentId(order.instrumentId)].back();
					if (trade.internalOrderId == orderId)
					{
						_orderIdSentVega.erase(orderId);
						LOG4CPLUS_INFO(_logger, "收到下单成交回报，orderId：" << orderId << "，成交量：" << trade.volumeTraded);
						return;
					}
				}
				if (order.orderStatus >= INSERT_FAILED)
				{
					_orderIdSentVega.erase(orderId);
					LOG4CPLUS_INFO(_logger, "收到下单状态回报，orderId：" << orderId << "，状态：" << ORDER_STATUS[order.orderStatus]);
					return;
				}
			}
		}

		//既有订单未全部处理
		if (!_orderIdSentVega.empty())
		{
			//LOG4CPLUS_DEBUG(_logger, "还有" << _orderIdSentVega.size() << "没有回报");
			return;
		}

		//平vega
		if (_totalVega > _vegaBaseline + _vegaThreshold)
		{
			if (overVega <= 0)
			{
				_overVegaStartTime = steady_clock::now();
				overVega = 1;
			}
			else
			{
				auto nowTime = steady_clock::now();
				if (duration_cast<milliseconds>(nowTime - _overVegaStartTime).count() >= _timeDelay)
				{
					LOG4CPLUS_INFO(_logger, "触发再平衡！vega值为：" << _totalVega << ",vega阈值为：" << _vegaBaseline - _vegaThreshold << "->" << _vegaBaseline + _vegaThreshold);
					reBalanceVega(_vegaBaseline + _vegaThreshold - _totalVega);
				}
			}
		}
		else if (_totalVega < _vegaBaseline - _vegaThreshold)
		{
			if (overVega >= 0)
			{
				_overVegaStartTime = steady_clock::now();
				overVega = -1;
			}
			else
			{
				auto nowTime = steady_clock::now();
				if (duration_cast<milliseconds>(nowTime - _overVegaStartTime).count() >= _timeDelay)
				{
					LOG4CPLUS_INFO(_logger, "触发再平衡！vega值为：" << _totalVega << ",vega阈值为：" << _vegaBaseline - _vegaThreshold << "->" << _vegaBaseline + _vegaThreshold);
					reBalanceVega(_vegaBaseline - _vegaThreshold - _totalVega);
				}
			}
		}
		else
		{
			overVega = 0;
		}
	}
	else
	{
		//平vega
		if (_totalVega > _vegaBaseline + _vegaThreshold)
		{
			if (overVega <= 0)
			{
				_overVegaStartTime = steady_clock::now();
				overVega = 1;
			}
			else
			{
				auto nowTime = steady_clock::now();
				if (duration_cast<milliseconds>(nowTime - _overVegaStartTime).count() >= _timeDelay)
				{
					LOG4CPLUS_INFO(_logger, "触发再平衡！vega值为：" << _totalVega << ",vega阈值为：" << _vegaBaseline - _vegaThreshold << "->" << _vegaBaseline + _vegaThreshold);
					reBalanceVega(_vegaBaseline + _vegaThreshold - _totalVega);
				}
			}
		}
		else if (_totalVega < _vegaBaseline - _vegaThreshold)
		{
			if (overVega >= 0)
			{
				_overVegaStartTime = steady_clock::now();
				overVega = -1;
			}
			else
			{
				auto nowTime = steady_clock::now();
				if (duration_cast<milliseconds>(nowTime - _overVegaStartTime).count() >= _timeDelay)
				{
					LOG4CPLUS_INFO(_logger, "触发再平衡！vega值为：" << _totalVega << ",vega阈值为：" << _vegaBaseline - _vegaThreshold << "->" << _vegaBaseline + _vegaThreshold);
					reBalanceVega(_vegaBaseline - _vegaThreshold - _totalVega);
				}
			}
		}
		else
		{
			overVega = 0;
			_lastOrderInsertedFlagVega = true;
			_lastOrderCostNumVega = 0;
		}
	}
}

bool ReBalanceStrategy::applyRebalanceInstrument(const std::vector<int> &instrumentList_)
{
	try
	{
		auto instrumentSize = InstrumentManager::getInstance().getInstrumentsSize();
		for (int index : instrumentList_)
		{
			if (index >= instrumentSize || index < 0)
			{
				stringstream ss;
				ss << "对冲合约索引编号(" << index << ")超出范围[0," << instrumentSize << "]";
				throw out_of_range(ss.str());
			}

			_reBalanceInstruments.insert(index);
		}
		return true;
	}
	catch (const exception &e)
	{
		LOG4CPLUS_ERROR(_logger, "配置用于再平衡的对冲合约时出现异常.异常信息:" << e.what());
		return false;
	}
	catch (...)
	{
		LOG4CPLUS_ERROR(_logger, "配置用于再平衡的对冲合约时出现异常.异常信息:无");
		return false;
	}
}

//再平衡vega
void ReBalanceStrategy::reBalanceVega(double vegaChangeTarget_)
{
    auto instruments = InstrumentManager::getInstance().getInstruments();

	if (_lastOrderInsertedFlagVega == true)
	{
		_costPerVegaList.clear();

		//int deltaSign = (_totalDelta > 0.0) - (_totalDelta < 0.0);
		for (auto& instrumentIndex : _reBalanceInstruments)
		{
			auto& instrument = instruments[instrumentIndex];
			if (instrument.theoreticalPrice == UNINITIALIZED_INT || instrument.theoreticalPrice == 0)
			{
				continue;
			}

			//double delta = OptionPricingUtility::getDelta(instrument);
			double vega = OptionPricingUtility::getVega(instrument);
			if (vega < _vegaFilter)
			{
				continue;
			}
			//可以加入delta惩罚项，但是要注意惩罚项不应使此项变号
			double riskvalue = vega;// -_deltaPenaltyFactor * deltaSign * delta;

			Risk& risk = _riskMapCache[instrument.instrumentId];
			int netpostion = risk.longPosition - risk.shortPosition;
			if (vega * vegaChangeTarget_ > 0.0)
			{
				//没有报价
				if (instrument.ask1PriceOnMarket < 1)
				{
					continue;
				}
				//所含风险与目标变化同向，买多，越贵越不划算
				double cost = (double)(instrument.ask1PriceOnMarket - instrument.theoreticalPrice) / instrument.minTickMultiplier*instrument.instrumentMultiplier;//基础cost，即平仓cost
				double costperrisk = cost / abs(riskvalue);

				//开多，没有保证金
				_costPerVegaList.push_back({ instrumentIndex, OPEN, LONG_, costperrisk });

				//已有空单，可平空
				if (netpostion < 0)
				{
					//cost -= get50ETFOptionMarginTimeCost(instrument);//平空奖励
					_costPerVegaList.push_back({ instrumentIndex, CLOSE, LONG_, costperrisk });
				}
			}
			else if(vega * vegaChangeTarget_ < 0.0)
			{
				//没有报价
				if (instrument.bid1PriceOnMarket < 1)
				{
					continue;
				}
				
				//所含风险与目标变化反向，卖空，越便宜越不划算
				double cost = (double)(instrument.theoreticalPrice - instrument.bid1PriceOnMarket) / instrument.minTickMultiplier*instrument.instrumentMultiplier;//基础cost，即平仓cost

				//已有多单，可平多
				if (netpostion > 0)
				{
					_costPerVegaList.push_back({ instrumentIndex, CLOSE, SHORT_, cost / abs(riskvalue) });
				}

				//开空，有保证金惩罚
				//cost += get50ETFOptionMarginTimeCost(instrument);//开空惩罚
				double S = OptionPricingUtility::getS(instrument);
				double X = (double)instrument.strike / instrument.minTickMultiplier;
				if ((instrument.isCall == CALL && X < S + 0.15) || (instrument.isCall == PUT && X > S - 0.15))
				{
					_costPerVegaList.push_back({ instrumentIndex, OPEN, SHORT_, cost / abs(riskvalue) });
				}
			}
			else
			{
				return;
			}
		}
		if (_costPerVegaList.size() == 0)
		{
			LOG4CPLUS_DEBUG(_logger, "没有costPerVegaList");
			return;
		}

		auto compareItem = [](CompareItem &a, CompareItem &b)
		{
			if (abs(a._costperrisk - b._costperrisk) < EPSILON_FOR_EQUALITY_COMPARISON)
			{
				//open:0, close:1
				//优先平仓在此体现
				return a._openorclose > b._openorclose;
			}
			else
			{
				return a._costperrisk < b._costperrisk;
			}
		};
		std::sort(_costPerVegaList.begin(), _costPerVegaList.end(), compareItem);
	}
	
	LOG4CPLUS_DEBUG(_logger, "costPerVegaList:");
	for (auto& item : _costPerVegaList)
	{
		LOG4CPLUS_DEBUG(_logger, "{instrumentIndex=" << item._instrumentIndex << ",openclose=" << item._openorclose << ",longshort=" << item._longorshort << ",costperrisk=" << item._costperrisk << "},");
	}

	auto& item = _costPerVegaList[_lastOrderCostNumVega];
	int index = item._instrumentIndex;
	auto& instrument = instruments[index];
	double vega = OptionPricingUtility::getVega(instrument);

	int64_t orderPrice;
	int volToOrder;
	if (item._openorclose == CLOSE)
	{
		if (item._longorshort == LONG_)
		{
			int validvolume = _riskMapCache[instrument.instrumentId].shortPosition;
			if (validvolume == 0) return;

			if (abs(vegaChangeTarget_) >= abs(vega)*validvolume*instrument.instrumentMultiplier)
			{
				LOG4CPLUS_DEBUG(_logger, "下单买平，价格：" << instrument.ask1PriceOnMarket << "，理论委托量：" << validvolume);

				orderPrice = instrument.ask1PriceOnMarket;
				volToOrder = splitVolume(validvolume);
			}
			else
			{
				int ordervolume = (int)ceil(vegaChangeTarget_ / vega / instrument.instrumentMultiplier);
				if (ordervolume <= 0) return;
				LOG4CPLUS_DEBUG(_logger, "下单买平，价格：" << instrument.ask1PriceOnMarket << "，理论委托量：" << ordervolume);

				orderPrice = instrument.ask1PriceOnMarket;
				volToOrder = splitVolume(ordervolume);
			}
		}
		else// if(item._longorshort == SHORT_)
		{
			int validvolume = _riskMapCache[instrument.instrumentId].longPosition;
			if (validvolume == 0) return;

			if (abs(vegaChangeTarget_) >= abs(vega)*validvolume*instrument.instrumentMultiplier)
			{
				LOG4CPLUS_DEBUG(_logger, "下单卖平，价格：" << instrument.bid1PriceOnMarket << "，理论委托量：" << validvolume);

				orderPrice = instrument.bid1PriceOnMarket;
				volToOrder = splitVolume(validvolume);
			}
			else
			{
				int ordervolume = (int)ceil(vegaChangeTarget_ / vega / instrument.instrumentMultiplier);
				if (ordervolume <= 0) return;
				LOG4CPLUS_DEBUG(_logger, "下单卖平，价格：" << instrument.bid1PriceOnMarket << "，理论委托量：" << ordervolume);

				orderPrice = instrument.bid1PriceOnMarket;
				volToOrder = splitVolume(ordervolume);
			}
		}
	}
	else// if(item._openorclose == OPEN)
	{
		if (item._longorshort == LONG_)
		{
			int validvolume = instrument.bid1VolumeOnMarket;
			if (validvolume == 0) return;

			if (abs(vegaChangeTarget_) >= abs(vega)*validvolume*instrument.instrumentMultiplier)
			{
				LOG4CPLUS_DEBUG(_logger, "下单买开，价格：" << instrument.ask1PriceOnMarket << "，理论委托量：" << validvolume);

				orderPrice = instrument.ask1PriceOnMarket;
				volToOrder = splitVolume(validvolume);
			}
			else
			{
				int ordervolume = (int)ceil(vegaChangeTarget_ / vega / instrument.instrumentMultiplier);
				if (ordervolume <= 0) return;
				LOG4CPLUS_DEBUG(_logger, "下单买开，价格：" << instrument.ask1PriceOnMarket << "，理论委托量：" << ordervolume);

				orderPrice = instrument.ask1PriceOnMarket;
				volToOrder = splitVolume(ordervolume);
			}
		}
		else// if(item._longorshort == SHORT_)
		{
			int validvolume = instrument.ask1VolumeOnMarket;
			if (validvolume == 0) return;

			if (abs(vegaChangeTarget_) >= abs(vega)*validvolume*instrument.instrumentMultiplier)
			{
				LOG4CPLUS_DEBUG(_logger, "下单卖开，价格：" << instrument.bid1PriceOnMarket << "，理论委托量：" << validvolume);

				orderPrice = instrument.bid1PriceOnMarket;
				volToOrder = splitVolume(validvolume);
			}
			else
			{
				int ordervolume = -(int)ceil(vegaChangeTarget_ / vega / instrument.instrumentMultiplier);
				if (ordervolume <= 0) return;
				LOG4CPLUS_DEBUG(_logger, "下单卖开，价格：" << instrument.bid1PriceOnMarket << "，理论委托量：" << ordervolume);

				orderPrice = instrument.bid1PriceOnMarket;
				volToOrder = splitVolume(ordervolume);
			}
		}
	}

	int internalOrderId = orderIdGenerator++;
	_orderIdSentVega.insert(internalOrderId);
	sendOrder(index, orderPrice, volToOrder, item._longorshort, item._openorclose, instrument.exchangeId, LIMIT, _defaultMatchCondition, internalOrderId);
	_lastOrderInsertedFlagVega = false;
	_lastInternalOrderIdVega = internalOrderId;
}

//再平衡delta
void ReBalanceStrategy::reBalanceDelta(double deltaChangeTarget_)
{
	auto instruments = InstrumentManager::getInstance().getInstruments();

	if (_nowLeg.putFinishFlag && _nowLeg.callFinishFlag)
	{
		auto nowtime = steady_clock::now();
		if (duration_cast<milliseconds>(nowtime - _overDeltaStartTime).count() >= _replayDelay)
		{
			_lastOrderCostNumDelta = 0;
		}
		getSOrderBook();
	}

	if (deltaChangeTarget_ < 0.)
	{
		if (!_SOrderBooks.bidOrderBook.size())
		{
			LOG4CPLUS_DEBUG(_logger, "没有bidOrderBook");
			return;
		}

		LOG4CPLUS_DEBUG(_logger, "bidOrderBook:");
		for (auto& item : _SOrderBooks.bidOrderBook)
		{
			LOG4CPLUS_DEBUG(_logger, "{Sprice=" << item.price << ",volume=" << item.volume << ",putIndex=" << item.putIndex << ",callIndex=" << item.callIndex << ",putLevel=" << item.putLevel << ",callLevel=" << item.callLevel);
		}

        assert(_lastOrderCostNumDelta >= 0);
		if (static_cast<size_t>(_lastOrderCostNumDelta) >= _SOrderBooks.bidOrderBook.size() || _lastOrderCostNumDelta >= _maxHedgeLevel)
		{
			_lastOrderCostNumDelta = 0;
			getSOrderBook();
			return;
		}
		auto& item = _SOrderBooks.bidOrderBook[_lastOrderCostNumDelta];
		LOG4CPLUS_DEBUG(_logger, "用于对冲的S OrderBook价格：" << item.price);
		auto putIndex = item.putIndex;
		auto callIndex = item.callIndex;
		//期权
		if (putIndex != callIndex)
		{
			auto& putInstrument = instruments[putIndex];
			auto& callInstrument = instruments[callIndex];

			auto S0 = OptionPricingUtility::getS(putInstrument);

			//卖call,买put
			int putShortPos = putInstrument.totalClosableShortPosition;
			int callLongPos = callInstrument.totalClosableLongPosition;
			int putValidPosition = putInstrument.ask1VolumeOnMarket;
			int callValidPosition = callInstrument.bid1VolumeOnMarket;
			int needVolume = (int)ceil(-deltaChangeTarget_ / S0 / putInstrument.instrumentMultiplier);

			int availableVolume = min(min(putValidPosition, callValidPosition), needVolume);
			int orderVolume = splitVolume(availableVolume);
			if (orderVolume == 0) return;

			int volToOrder;
			Leg newleg;
			if (putShortPos && callLongPos)
			{
				volToOrder = min(min(putShortPos, callLongPos), orderVolume);
				LOG4CPLUS_DEBUG(_logger, "下单卖平call买平put，理论委托量：" << volToOrder);
				newleg.callIsClose = CLOSE;
				newleg.putIsClose = CLOSE;
			}
			else if (putShortPos)
			{
				volToOrder = min(min(putShortPos, (int)callInstrument.bid1VolumeOnMarket), orderVolume);
				LOG4CPLUS_DEBUG(_logger, "下单卖开call买平put，理论委托量：" << volToOrder);
				newleg.callIsClose = OPEN;
				newleg.putIsClose = CLOSE;
			}
			else if (callLongPos)
			{
				volToOrder = min(min((int)putInstrument.ask1VolumeOnMarket, callLongPos), orderVolume);
				LOG4CPLUS_DEBUG(_logger, "下单卖平call买开put，理论委托量：" << volToOrder);
				newleg.callIsClose = CLOSE;
				newleg.putIsClose = OPEN;
			}
			else
			{
				volToOrder = min(min((int)putInstrument.ask1VolumeOnMarket, (int)callInstrument.bid1VolumeOnMarket), orderVolume);
				LOG4CPLUS_DEBUG(_logger, "下单卖开call买开put，理论委托量：" << volToOrder);
				newleg.callIsClose = OPEN;
				newleg.putIsClose = OPEN;
			}

			if (volToOrder <= 0)
			{
				LOG4CPLUS_DEBUG(_logger, "负数委托！");
				return;
			}

			int internalOrderIdCall = orderIdGenerator++;
			sendOrder(callIndex, callInstrument.bid1PriceOnMarket, volToOrder, SHORT_, newleg.callIsClose, callInstrument.exchangeId, LIMIT, _defaultMatchCondition, internalOrderIdCall);
			int internalOrderIdPut = orderIdGenerator++;
			sendOrder(putIndex, putInstrument.ask1PriceOnMarket, volToOrder, LONG_, newleg.putIsClose, putInstrument.exchangeId, LIMIT, _defaultMatchCondition, internalOrderIdPut);

			newleg.callIndex = callIndex;
			newleg.callOrderId = internalOrderIdCall;
			newleg.putIndex = putIndex;
			newleg.putOrderId = internalOrderIdPut;
			newleg.volume = volToOrder;
			newleg.longDelta = false;
			newleg.putFinishFlag = newleg.callFinishFlag = false;
			_nowLeg = newleg;
		}
		else
		{
			auto& underInstrument = instruments[callIndex];
			auto S0 = OptionPricingUtility::getS(underInstrument);
			int underLongPos = _riskMapCache[underInstrument.instrumentId].longPosition;
			int needVolume = (int)ceil(-deltaChangeTarget_ / S0 / underInstrument.instrumentMultiplier);

			int volToOrder;
			Leg newleg;
			if (underLongPos)
			{
				volToOrder = min(needVolume, underLongPos);
				LOG4CPLUS_DEBUG(_logger, "下单卖平现货，理论委托量：" << volToOrder);
				newleg.putIsClose = newleg.callIsClose = CLOSE;
			}
			else
			{
				volToOrder = min(needVolume, (int)underInstrument.bid1VolumeOnMarket);
				LOG4CPLUS_DEBUG(_logger, "下单卖开现货，理论委托量：" << volToOrder);
				newleg.putIsClose = newleg.callIsClose = OPEN;
			}

			if (volToOrder <= 0)
			{
				LOG4CPLUS_DEBUG(_logger, "负数委托！");
				return;
			}
			int internalOrderIdUnder = orderIdGenerator++;
			sendOrder(callIndex, underInstrument.bid1PriceOnMarket, volToOrder, SHORT_, newleg.callIsClose, underInstrument.exchangeId, LIMIT, _defaultMatchCondition, internalOrderIdUnder);

			newleg.callIndex = callIndex;
			newleg.callOrderId = internalOrderIdUnder;
			newleg.volume = volToOrder;
			newleg.longDelta = false;
			newleg.callFinishFlag = false;//只有一腿，因为现货和call的下单处理方式一样，这里当做put已完成
			_nowLeg = newleg;
		}
	}
	else if (deltaChangeTarget_ > 0.)
	{
		if(!_SOrderBooks.askOrderBook.size())
		{
			LOG4CPLUS_DEBUG(_logger, "没有askOrderBook");
			return;
		}

		LOG4CPLUS_DEBUG(_logger, "askOrderBook:");
		for (auto& item : _SOrderBooks.bidOrderBook)
		{
			LOG4CPLUS_DEBUG(_logger, "{Sprice=" << item.price << ",volume=" << item.volume << ",putIndex=" << item.putIndex << ",callIndex=" << item.callIndex << ",putLevel=" << item.putLevel << ",callLevel=" << item.callLevel);
		}

        assert(_lastOrderCostNumDelta >= 0);
		if (static_cast<size_t>(_lastOrderCostNumDelta) >= _SOrderBooks.askOrderBook.size() || _lastOrderCostNumDelta >= _maxHedgeLevel)
		{
			_lastOrderCostNumDelta = 0;
			getSOrderBook();
			return;
		}
		auto& item = _SOrderBooks.askOrderBook[_lastOrderCostNumDelta];
		LOG4CPLUS_DEBUG(_logger, "用于对冲的S OrderBook价格：" << item.price);
		auto putIndex = item.putIndex;
		auto callIndex = item.callIndex;
		//期权
		if (putIndex != callIndex)
		{
			auto& putInstrument = instruments[putIndex];
			auto& callInstrument = instruments[callIndex];

			auto S0 = OptionPricingUtility::getS(putInstrument);

			//卖put,买call
			int putLongPos = putInstrument.totalClosableLongPosition;
			int callShortPos = callInstrument.totalClosableShortPosition;
			int putValidPosition = putInstrument.bid1VolumeOnMarket;
			int callValidPosition = callInstrument.ask1VolumeOnMarket;
			int needVolume = (int)ceil(deltaChangeTarget_ / S0 / putInstrument.instrumentMultiplier);

			int availableVolume = min(min(putValidPosition, callValidPosition), needVolume);
			int orderVolume = splitVolume(availableVolume);
			if (orderVolume == 0) return;

			int volToOrder;
			Leg newleg;
			if (putLongPos && callShortPos)
			{
				volToOrder = min(min(putLongPos, callShortPos), orderVolume);
				LOG4CPLUS_DEBUG(_logger, "下单买平call卖平put，理论委托量：" << volToOrder);
				newleg.callIsClose = CLOSE;
				newleg.putIsClose = CLOSE;
			}
			else if (putLongPos)
			{
				volToOrder = min(min(putLongPos, (int)callInstrument.ask1VolumeOnMarket), orderVolume);
				LOG4CPLUS_DEBUG(_logger, "下单买开call卖平put，理论委托量：" << volToOrder);
				newleg.callIsClose = OPEN;
				newleg.putIsClose = CLOSE;
			}
			else if (callShortPos)
			{
				volToOrder = min(min((int)putInstrument.bid1VolumeOnMarket, callShortPos), orderVolume);
				LOG4CPLUS_DEBUG(_logger, "下单买平call卖开put，理论委托量：" << volToOrder);
				newleg.callIsClose = CLOSE;
				newleg.putIsClose = OPEN;
			}
			else
			{
				volToOrder = min(min((int)putInstrument.bid1VolumeOnMarket, (int)callInstrument.ask1VolumeOnMarket), orderVolume);
				LOG4CPLUS_DEBUG(_logger, "下单买开call卖开put，理论委托量：" << volToOrder);
				newleg.callIsClose = OPEN;
				newleg.putIsClose = OPEN;
			}

			if (volToOrder <= 0)
			{
				LOG4CPLUS_DEBUG(_logger, "负数委托！");
				return;
			}

			int internalOrderIdCall = orderIdGenerator++;
			sendOrder(callIndex, callInstrument.ask1PriceOnMarket, volToOrder, LONG_, newleg.callIsClose, callInstrument.exchangeId, LIMIT, _defaultMatchCondition, internalOrderIdCall);
			int internalOrderIdPut = orderIdGenerator++;
			sendOrder(putIndex, putInstrument.bid1PriceOnMarket, volToOrder, SHORT_, newleg.putIsClose, putInstrument.exchangeId, LIMIT, _defaultMatchCondition, internalOrderIdPut);

			newleg.callIndex = callIndex;
			newleg.callOrderId = internalOrderIdCall;
			newleg.putIndex = putIndex;
			newleg.putOrderId = internalOrderIdPut;
			newleg.volume = volToOrder;
			newleg.longDelta = true;
			newleg.putFinishFlag = newleg.callFinishFlag = false;
			_nowLeg = newleg;
		}
		else
		{
			auto& underInstrument = instruments[callIndex];
			auto S0 = OptionPricingUtility::getS(underInstrument);
			int underShortPos = _riskMapCache[underInstrument.instrumentId].shortPosition;
			int needVolume = (int)ceil(deltaChangeTarget_ / S0 / underInstrument.instrumentMultiplier);

			int volToOrder;
			Leg newleg;
			if (underShortPos)
			{
				volToOrder = min(needVolume, underShortPos);
				LOG4CPLUS_DEBUG(_logger, "下单买平现货，理论委托量：" << volToOrder);
				newleg.putIsClose = newleg.callIsClose = CLOSE;
			}
			else
			{
				volToOrder = min(needVolume, (int)underInstrument.bid1VolumeOnMarket);
				LOG4CPLUS_DEBUG(_logger, "下单买开现货，理论委托量：" << volToOrder);
				newleg.putIsClose = newleg.callIsClose = OPEN;
			}

			if (volToOrder <= 0)
			{
				LOG4CPLUS_DEBUG(_logger, "负数委托！");
				return;
			}

			int internalOrderIdUnder = orderIdGenerator++;
			sendOrder(callIndex, underInstrument.bid1PriceOnMarket, volToOrder, LONG_, newleg.callIsClose, underInstrument.exchangeId, LIMIT, _defaultMatchCondition, internalOrderIdUnder);

			newleg.callIndex = callIndex;
			newleg.callOrderId = internalOrderIdUnder;
			newleg.volume = volToOrder;
			newleg.longDelta = true;
			newleg.callFinishFlag = false;//只有一腿，因为现货和call的下单处理方式一样，这里当做put已完成
			_nowLeg = newleg;
		}
	}
	else
	{
		return;
	}
}

int ReBalanceStrategy::splitVolume(int volume_)
{
	if (volume_ / _maxAvailableVolume)
	{
		return _maxAvailableVolume;
	}
	else
	{
		return volume_ % _maxAvailableVolume;
	}
}

double ReBalanceStrategy::get50ETFOptionMarginTimeCost(const Instrument& ins)
{
	return OptionPricingUtility::get50ETFOptionMargin(ins)*(exp(OptionPricingUtility::getT(ins)*OptionPricingUtility::getR(ins)) - 1.0);
}

bool ReBalanceStrategy::cleanUpStrategyJobs()
{
    bool ret = Strategy::cleanUpStrategyJobs();
    _pBaseInstrument = nullptr;
	_lastOrderInsertedFlagVega = true;
	_lastOrderCostNumVega = 0;
	_lastInternalOrderIdVega = 0;
	_orderIdSentVega.clear();
	_costPerVegaList.clear();

	_SOrderBooks = OrderBooks();
	_nowLeg = Leg();
    return ret;
}
bool ReBalanceStrategy::initStrategyJobs()
{
    Strategy::initStrategyJobs();
    
    // sanity check
    Instrument* instruments = InstrumentManager::getInstance().getInstruments();
    if (!instruments) 
    {
        LOG4CPLUS_ERROR(_logger, "Unable to get instruments array...");
        return false;
    }
    size_t instrumentsSize = InstrumentManager::getInstance().getInstrumentsSize();
    for (auto index : _appliedInstruments)
    {
        if (index < 0 || static_cast<size_t>(index) >= instrumentsSize || instruments[index].isDeleted) continue;
        if (_pBaseInstrument != nullptr && _pBaseInstrument !=  instruments[index].pBaseInstrument)
        {
            LOG4CPLUS_ERROR(_logger, "Base instruments differ among applied instruments...");
            return false;
        }
        _pBaseInstrument = instruments[index].pBaseInstrument;
    }
    if (!_pBaseInstrument)
    {
        LOG4CPLUS_ERROR(_logger, "No base instrument...");
        return false;
    }
    if (!_pBaseInstrument->pInstrumentConsolidator)
    {
        LOG4CPLUS_ERROR(_logger, "Base instrument is not of consolidate type...");
        return false;
    }
    auto instrumentIds = _pBaseInstrument->pInstrumentConsolidator->getChildInstrumentIds();
    for (auto instrumentId : instrumentIds)
    {
        _reBalanceInstruments.insert(hashInstrumentId(instrumentId));
    }
    
    return true;
}

void ReBalanceStrategy::getSOrderBook()
{
    assert (_pBaseInstrument && _pBaseInstrument->pInstrumentConsolidator);
    auto pConsolidator = dynamic_pointer_cast<OptionSyntheticConsolidator>(_pBaseInstrument->pInstrumentConsolidator);
    if (!pConsolidator)
    {
        LOG4CPLUS_ERROR(_logger, "Consolidator is not of OptionSyntheic type, cannot be used in this strategy...");
        return;
    }
    auto bidOrderBook = pConsolidator->getBidOrderBook();
    auto askOrderBook = pConsolidator->getAskOrderBook();
    for (auto it = bidOrderBook.rbegin(); it != bidOrderBook.rend(); ++it)
    {
        auto const& pair = *it;
        auto price = pair.first;
        for (auto pair1 : pair.second)
        {
            auto pCallInstrument = pair1.second.first;
            auto pPutInstrument = pair1.second.second;
            auto volume = pair1.first;
            OrderBook orderBook;
            orderBook.price = price;
            orderBook.volume = volume;
            orderBook.putIndex = pPutInstrument->instrumentIndex;
            orderBook.callIndex = pCallInstrument->instrumentIndex;
            orderBook.putLevel = 0;
            orderBook.callLevel = 0;
            _SOrderBooks.bidOrderBook.push_back(orderBook);
        }
    }
    for (auto it = askOrderBook.begin(); it != askOrderBook.end(); ++it)
    {
        auto const& pair = *it;
        auto price = pair.first;
        for (auto pair1 : pair.second)
        {
            auto pCallInstrument = pair1.second.first;
            auto pPutInstrument = pair1.second.second;
            auto volume = pair1.first;
            OrderBook orderBook;
            orderBook.price = price;
            orderBook.volume = volume;
            orderBook.putIndex = pPutInstrument->instrumentIndex;
            orderBook.callIndex = pCallInstrument->instrumentIndex;
            orderBook.putLevel = 0;
            orderBook.callLevel = 0;
            _SOrderBooks.askOrderBook.push_back(orderBook);
        }
    }
}

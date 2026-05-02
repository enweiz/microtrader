#include "CombineCurve.h"
#include "DatabaseManager.h"
#include "OptionPricingUtility.h"
#include "MarketDataService.h"
#include "InstrumentManager.h"
#include <chrono>
#include <iomanip>

using namespace std;
using namespace std::chrono;
using namespace date;

const unsigned int DEFAULT_freq = 3;
const unsigned int DEFAULT_MA = 33;

CombineCurve::CombineCurve(DatabaseVolatilityCurve databaseVolCurve_):
	VolatilityCurveBase(databaseVolCurve_), WingCurveBase(databaseVolCurve_)
{
	if (!log4cplus::Logger::exists("CombineCurve"))
	{
		initializeLogger("CombineCurve", 200 * (1 << 20), 20);
	}
	_logger = log4cplus::Logger::getInstance("CombineCurve");

	_freq = DEFAULT_freq;
	_MA = DEFAULT_MA;

	_curveTypeId = CURVE_TYPE_COMBINE_MA;
	setParameters(databaseVolCurve_.parameters);
	
	_MAdata = new double[_MA]();
}

CombineCurve::CombineCurve(std::string name_, ExchangeId exchangeId_, std::string underlyingId_, ExpiryDateType expDate_, double minSigma_, double maxSigma_, double minSpot_, double maxSpot_):
	VolatilityCurveBase(name_, exchangeId_, underlyingId_, expDate_, minSigma_, maxSigma_, minSpot_, maxSpot_, CURVE_TYPE_COMBINE_MA),
	WingCurveBase(name_, exchangeId_, underlyingId_, expDate_, minSigma_, maxSigma_, minSpot_, maxSpot_, CURVE_TYPE_COMBINE_MA)
{
	if (!log4cplus::Logger::exists("CombineCurve"))
	{
		initializeLogger("CombineCurve", 200 * (1 << 20), 20);
	}
	_logger = log4cplus::Logger::getInstance("CombineCurve");

	_freq = DEFAULT_freq;
	_MA = DEFAULT_MA;
	_MAdata = new double[_MA]();
}

CombineCurve::~CombineCurve()
{
	if (_MAdata != nullptr)
	{
		delete[] _MAdata;
	}
}

void CombineCurve::setFreq(int freq_)
{
	if (freq_ < 1)
	{
		_freq = 0;
	}
	else
	{
		_freq = freq_;
	}
	LOG4CPLUS_INFO(_logger, "曲线（"<< getName() << "）设定freq：" << _freq);
}

void CombineCurve::setMA(int MA_)
{
	if (MA_ < 1)
	{
		_MA = 1;
	}
	else
	{
		_MA = MA_;
	}
	LOG4CPLUS_INFO(_logger, "曲线（" << getName() << "）设定MA：" << _MA);
}

double CombineCurve::simpleFitImpliedSpot()
{
	if (!InstrumentManager::getInstance().isReady())
	{
		LOG4CPLUS_INFO(_logger, "不拟合基差！Instrument Manager is not Ready!");
		return 0.0;
	}
	if (_callInstruments.size() < 1)
	{
		LOG4CPLUS_INFO(_logger, "不拟合基差！因为没有数据点！");
		return 0.0;
	}
	double T = OptionPricingUtility::getT(**(_callInstruments.begin()));
	double r = OptionPricingUtility::getR(**(_callInstruments.begin()));
	LOG4CPLUS_DEBUG(_logger, "Fit offset(" << _name << "), T=" << T << ",r=" << r);

	double currentS = 0.0;
	std::vector<pair<double, double>> ss;    // 自动初始化为0.0

	vector<pair<Instrument, Instrument>> callPutInstruments;
	for (auto pPutInstrument : _putInstruments)
	{
		Instrument &putInstrument = *pPutInstrument;
		if (putInstrument.pPairInstrument == nullptr)
			continue;
		Instrument &callInstrument = *putInstrument.pPairInstrument;
		auto putStatus = putInstrument.tradingStatus;
		auto callStatus = putInstrument.tradingStatus;
		if (putStatus != InstrumentTradingStatus::Trading  || callStatus != InstrumentTradingStatus::Trading)
		{
			//LOG4CPLUS_DEBUG(_logger, "Call[" << callInstrument.instrumentId << "]或Put[" << putInstrument.instrumentId << "]行情["
			//	<< callStatus << "," << putStatus << "]不对，忽略！");
			continue;
		}
		callPutInstruments.push_back(make_pair(putInstrument, callInstrument));
	}
	LOG4CPLUS_DEBUG(_logger, "Finished copying instruments...");

	for (auto instrumentPair : callPutInstruments)
	{
		Instrument putInstrument = instrumentPair.first;
		Instrument callInstrument = instrumentPair.second;
		double X = OptionPricingUtility::getX(putInstrument) * putInstrument.minTickMultiplier;

		double singleS, spread = 0;
		if (_spotCalculationMethod == TradePrice || _spotCalculationMethod == TradePriceWithVolumeWeight)
		{
			double putPrice = 0.0, callPrice = 0.0;
			int putVolume = 0, callVolume = 0;

			if (_index2MarkerDataMap.find(putInstrument.instrumentIndex) != _index2MarkerDataMap.end())
			{
				auto lastmarketdata = _index2MarkerDataMap[putInstrument.instrumentIndex];
				putVolume = putInstrument.marketVolume - lastmarketdata.lastMarketVolume;
				putPrice = (double)(putInstrument.marketTurnover - lastmarketdata.lastMarketTurnover) / putVolume / putInstrument.instrumentMultiplier;

			}
			_index2MarkerDataMap[putInstrument.instrumentIndex] = MarketData({ putInstrument.marketVolume, putInstrument.marketTurnover });

			if (_index2MarkerDataMap.find(callInstrument.instrumentIndex) != _index2MarkerDataMap.end())
			{
				auto lastmarketdata = _index2MarkerDataMap[callInstrument.instrumentIndex];
				callVolume = callInstrument.marketVolume - lastmarketdata.lastMarketVolume;
				callPrice = (double)(callInstrument.marketTurnover - lastmarketdata.lastMarketTurnover) / callVolume / callInstrument.instrumentMultiplier;
			}
			_index2MarkerDataMap[callInstrument.instrumentIndex] = MarketData({ callInstrument.marketVolume, callInstrument.marketTurnover });

			if (putPrice > EPSILON_FOR_EQUALITY_COMPARISON && callPrice > EPSILON_FOR_EQUALITY_COMPARISON && putVolume > 0 && callVolume > 0)
			{
				singleS = OptionPricingUtility::getImpliedSpotForOneStrike(X, r, T, putPrice, callPrice, putInstrument.optionPricingModel);
				if (_spotCalculationMethod == TradePrice)
				{
					spread = 1;//等权
				}
				else if (_spotCalculationMethod == TradePriceWithVolumeWeight)
				{
					spread = putVolume + callVolume;//成交量加权
				}
			}
			else
			{
				continue;
			}
		}
		else
		{
			double putBid = putInstrument.bid1PriceOnMarket;
			double putAsk = putInstrument.ask1PriceOnMarket;
			double callBid = callInstrument.bid1PriceOnMarket;
			double callAsk = callInstrument.ask1PriceOnMarket;
			if (putBid == (numeric_limits<double>::min)() || putAsk == (numeric_limits<double>::min)() || callBid == (numeric_limits<double>::min)() || callBid == (numeric_limits<double>::min)()) continue;
			double impliedSpotBid = OptionPricingUtility::getImpliedSpotForOneStrike(X, r, T, putAsk, callBid, putInstrument.optionPricingModel);
			double impliedSpotAsk = OptionPricingUtility::getImpliedSpotForOneStrike(X, r, T, putBid, callAsk, putInstrument.optionPricingModel);

			double bidweight = 0.5;
			if (_spotCalculationMethod == QuoteVolumeWeight)
			{
				int spotBidVolume = putInstrument.ask1VolumeOnMarket + callInstrument.bid1VolumeOnMarket;
				int spotAskVolume = putInstrument.bid1VolumeOnMarket + callInstrument.ask1VolumeOnMarket;
				bidweight = (double)spotBidVolume / (spotBidVolume + spotAskVolume);
			}

			singleS = (impliedSpotBid*bidweight + impliedSpotAsk * (1.0 - bidweight)) / putInstrument.minTickMultiplier;
			spread = impliedSpotAsk - impliedSpotBid;
			//LOG4CPLUS_DEBUG(_logger, "拟合基差：CallBid[" << callBid << "],CallAsk[" << callAsk << "],PutBid[" << putBid << "],PutAsk[" << putAsk
			//	<< "],X[" << X << "],r[" << r << "]->ImpliedBid=" << impliedSpotBid << ", ImpliedAsk=" << impliedSpotAsk
			//	<< "],singleS[" << singleS << "],spread[" << spread << "] ");
		}

		if (singleS >= _minSpot && _maxSpot >= singleS && spread != 0)
		{
			ss.push_back(make_pair(singleS, spread));
		}
	}
	//去掉最大的10%和最小的10%
	int trimNum = round((double)ss.size() * 0.1);
	//int trimNum = 1;
	if (trimNum != 0)
	{
		sort(ss.begin(), ss.end(), [](pair<double, double> &a, pair<double, double> &b) {return a.first < b.first; });
		for (int i = 0; i < trimNum; ++i)
		{
			ss.erase(ss.begin());
			ss.erase(ss.end() - 1);
		}
	}

	//极端情况没有一个有效点，直接返回
	if (ss.size() == 0)
	{
		LOG4CPLUS_ERROR(_logger, "无法拟合基差，因为无有效点！");
		return 0.0;
	}
	double sumOfS = 0.0, sumOfInverseSpread = 0.0;
	for (size_t k = 0; k < ss.size(); k++)
	{
		sumOfInverseSpread += 1 / ss[k].second;
		sumOfS += ss[k].first / ss[k].second;
	}

	//极端情况下有可能所有vega为零
	if (abs(sumOfInverseSpread) > EPSILON_FOR_EQUALITY_COMPARISON)
	{
		currentS = sumOfS / sumOfInverseSpread;
		LOG4CPLUS_INFO(_logger, "拟合基差-->" << currentS << ",freq=" << _freq << ",MA=" << _MA << ",SpotCalculationMethod=" << _spotCalculationMethod << ",baseChoice=" << _baseChoice);
		return currentS;
	}

	return 0.0;
}

FittingResult CombineCurve::fitOffset()
{
	if (_startflag == false)
	{
		_lastTimePoint = steady_clock::now();
		_startflag = true;
		LOG4CPLUS_DEBUG(_logger, "创世纪");
	}

	auto nowTime = steady_clock::now();
	auto recentS = simpleFitImpliedSpot();
	if (recentS == 0.0)
	{
		LOG4CPLUS_DEBUG(_logger, "计算出当前S为0，无效");
		return FittingResult::Bad;
	}

	double S0 = 0.0;
	for (auto pInstrument : _callInstruments)
	{
		if (_baseChoice == UnderlyingActuals)
		{
			S0 = OptionPricingUtility::getS0(*pInstrument);
			break;
		}
		else if (_baseChoice == CorrespondFutures)
		{
			//这里可以改成函数
			S0 = getFuturePrice(*pInstrument);
			break;
		}
	}
	if (S0 < EPSILON_FOR_EQUALITY_COMPARISON)
	{
		for (auto pInstrument : _putInstruments)
		{
			if (_baseChoice == UnderlyingActuals)
			{
				S0 = OptionPricingUtility::getS0(*pInstrument);
				break;
			}
			else if (_baseChoice == CorrespondFutures)
			{
				//这里可以改成函数
				S0 = getFuturePrice(*pInstrument);
				break;
			}
		}
	}
	if (S0 < EPSILON_FOR_EQUALITY_COMPARISON)
	{
		LOG4CPLUS_ERROR(_logger, "没有有效S0");
		return FittingResult::Bad;
	}

	double nowBOS = recentS - S0;//用来平滑的是基差
	_recentBOS = nowBOS;//记录非零当前S值
	LOG4CPLUS_DEBUG(_logger, "计算出当前基差：" << nowBOS);

	//这里是ms
	auto lastedtime = duration_cast<milliseconds>(nowTime - _lastTimePoint).count();
	LOG4CPLUS_DEBUG(_logger, "时间计量：" << lastedtime << "ms");
	//_iterpos指向当前数据
	//已过去太久，需要完全重新填数
	if (lastedtime >= _freq * (2 * _MA - 1) * 1000)
	{
		_index2MarkerDataMap.clear();
		_iterpos = 0;
		_MAdata[_iterpos] = nowBOS;
		for (unsigned int i = 1; i < _MA; ++i)
		{
			_MAdata[i] = 0.0;
		}
		
		_lastTimePoint = nowTime;
		LOG4CPLUS_DEBUG(_logger, "时间过去过久，重新开始填充");
	}
	else if (lastedtime >= _freq * 1000)//已过去未满一整个周期
	{
		//nowpos是可以大于_MA的,是增量
		int nowpos = lastedtime / _freq / 1000;
		double lastBOS = _MAdata[_iterpos];
		for (int i = _iterpos; i < _iterpos + nowpos; ++i)
		{
			_MAdata[i%_MA] = lastBOS;
		}
		_iterpos = (_iterpos + nowpos) % _MA;
		_MAdata[_iterpos] = nowBOS;

		seconds addtime(nowpos * _freq);
		_lastTimePoint += addtime;
		LOG4CPLUS_DEBUG(_logger, "正常填充，续" << addtime.count() << "s");
	}
	else//刚过去未满一个_freq
	{
		_MAdata[_iterpos] = nowBOS;
		LOG4CPLUS_DEBUG(_logger, "时候未到一freq，更新");
		return FittingResult::Good;
	}

	int totalBOSnum = 0;
	double totalBOS = 0.0;
	for (unsigned int i = 0; i < _MA; ++i)
	{
		if (abs(_MAdata[i]) > EPSILON_FOR_EQUALITY_COMPARISON)
		{
			totalBOS += _MAdata[i];
			++totalBOSnum;
		}
	}
	if (totalBOSnum > 0)
	{
		double currentBOS = totalBOS / totalBOSnum;
		setBaseOffset(currentBOS);
		_MABOS = currentBOS;//记录非零MA BOS
		LOG4CPLUS_DEBUG(_logger, "拟合当前BOS-->" << _recentBOS << "，得到平滑BOS-->" << _MABOS);
		return FittingResult::Good;
	}
	return FittingResult::Trivial;
}

//本曲线直接set基差
void CombineCurve::setBaseOffset(double bos)
{
	for (auto pInstrument : _callInstruments)
	{
		pInstrument->pExpiry->baseOffset = round(bos * pInstrument->minTickMultiplier);
	}
	for (auto pInstrument : _putInstruments)
	{
		pInstrument->pExpiry->baseOffset = round(bos * pInstrument->minTickMultiplier);
	}
}

double CombineCurve::getFuturePrice(const Instrument &ins)
{
	Instrument *instruments = InstrumentManager::getInstance().getInstruments();
    stringstream ss;
    year_month_day expiryDate = ins.expDate;
    ss << "IH" << setw(2) << setfill('0') << static_cast<int>(expiryDate.year()) / 100 << expiryDate.month() << endl;
	string baseInstrumentIdStr = ss.str();//fantasy!
	int baseInstrumentId = hashInstrumentId(baseInstrumentIdStr);
	if (baseInstrumentId < 0 || baseInstrumentId >= InstrumentManager::getInstance().getInstrumentsSize())
	{
		throw InternalErrorCode::OPTION_PRICING_FIND_BASE_FAILURE;
	}
	Instrument *baseInstrument = instruments + baseInstrumentId;
	double result;
	if (baseInstrument->ask1PriceOnMarket != UNINITIALIZED_INT && baseInstrument->bid1PriceOnMarket != UNINITIALIZED_INT)
	{
		result = (double)((baseInstrument->ask1PriceOnMarket + baseInstrument->bid1PriceOnMarket) * 0.5) / baseInstrument->minTickMultiplier / ins.baseInstrumentMultiplier;
	}
	else if (baseInstrument->ask1PriceOnMarket != UNINITIALIZED_INT)
	{
		result = baseInstrument->ask1PriceOnMarket / ins.baseInstrumentMultiplier;
	}
	else if (baseInstrument->bid1PriceOnMarket != UNINITIALIZED_INT)
	{
		result = baseInstrument->bid1PriceOnMarket / ins.baseInstrumentMultiplier;
	}
	else
	{
		result = (numeric_limits<double>::min)();
	}

	return result;
}

void CombineCurve::setParameters(std::string parameters_)
{
    WingCurveBase::setParameters(parameters_);
	vector<string> params = split(parameters_, INNER_LEVEL_1_DELIMINATOR);
	for (auto param : params)
	{
		vector<string> keyValuePair = split(param, INNER_LEVEL_3_DELIMINATOR);
		auto key = keyValuePair[0];
		auto value = stod(keyValuePair[1]);
		if (key == "freq")
		{
			setFreq(value);
		}
		else if (key == "ma")
		{
			setMA(value);
		}
		else if (key == "spotcalculationmethod")
		{
			_spotCalculationMethod = SpotCalculationMethod(int(value));
		}
		else if (key == "basechoice")
		{
			_baseChoice = BaseChoice(int(value));
		}
		else if (key == "recentBOS" || key == "MABOS")
		{
			//do nothing, cannot set these parameters manually
		}
	}
}

std::string CombineCurve::getParameters() const
{
	stringstream ss;
	ss  << WingCurveBase::getParameters() << INNER_LEVEL_1_DELIMINATOR
        << "freq" << INNER_LEVEL_3_DELIMINATOR << _freq << INNER_LEVEL_1_DELIMINATOR
		<< "ma" << INNER_LEVEL_3_DELIMINATOR << _MA << INNER_LEVEL_1_DELIMINATOR
		<< "spotcalculationmethod" << INNER_LEVEL_3_DELIMINATOR << int(_spotCalculationMethod) << INNER_LEVEL_1_DELIMINATOR
		<< "basechoice" << INNER_LEVEL_3_DELIMINATOR << int(_baseChoice) << INNER_LEVEL_1_DELIMINATOR
		<< "recentBOS" << INNER_LEVEL_3_DELIMINATOR << _recentBOS << INNER_LEVEL_1_DELIMINATOR
		<< "MABOS" << INNER_LEVEL_3_DELIMINATOR << _MABOS;
	return ss.str();
}

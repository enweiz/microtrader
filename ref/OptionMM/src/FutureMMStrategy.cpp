#include <configuru.hpp>

#include "FutureMMStrategy.h"
#include "OrderService.h"
#include "RiskService.h"
#include "InstrumentManager.h"
#include "TradingTimeManager.h"
#include "OptionPricingUtility.h"

using namespace std;
using namespace chrono;
using namespace configuru;
using namespace Eigen;

//#define MM_NO_LOG

bool FutureMM::SVMPredictor::initialize(string paraFilename_)
{
	try
	{
		auto cfg = parse_file("./SVMConfig/" + paraFilename_, JSON);

		_nFeatures = cfg["nfeatures"].as_integer<int>();
		_nClasses = cfg["nclasses"].as_integer<int>();
		_nVectors = cfg["nvectors"].as_integer<int>();
		_nRows = cfg["nrows"].as_integer<int>();
		_nCoefficients = cfg["ncoefficients"].as_integer<int>();
		_nIntercepts = cfg["nintercepts"].as_integer<int>();
		_kernelGamma = cfg["kernelgamma"].as_double();
		_kernelCoef = cfg["kernelcoef"].as_double();
		_kernelDegree = cfg["kerneldegree"].as_integer<int>();

		char kernelType = cfg["kerneltype"].as_string()[0];
		switch (kernelType)
		{
		case 'l':
			_kernelType = SVMKernelType::L;
			break;
		case 'p':
			_kernelType = SVMKernelType::P;
			break;
		case 'r':
			_kernelType = SVMKernelType::R;
			break;
		case 's':
			_kernelType = SVMKernelType::S;
			break;
		default:
			throw - 1;
			break;
		}

		_vectors.resize(_nVectors, _nFeatures);
		_coefficients.resize(_nCoefficients, _nVectors);
		_intercepts.resize(_nIntercepts);
		_featureMeans.resize(_nFeatures);
		_featureVars.resize(_nFeatures);
		_featureStds.resize(_nFeatures);
		_weights.resize(_nRows);
		_starts.resize(_nRows);
		_ends.resize(_nRows);

		auto vectors = cfg["vectors"].as_array();
		for (int i = 0; i < _vectors.rows(); ++i)
		{
			for (int j = 0; j < _vectors.cols(); ++j)
			{
				_vectors(i, j) = vectors[i][j].as_double();
			}
		}

		auto coefficients = cfg["coefficients"].as_array();
		for (int i = 0; i < _coefficients.rows(); ++i)
		{
			for (int j = 0; j < _coefficients.cols(); ++j)
			{
				_coefficients(i, j) = coefficients[i][j].as_double();
			}
		}

		auto intercepts = cfg["intercepts"].as_array();
		for (int i = 0; i < _intercepts.size(); ++i)
		{
			_intercepts(i) = intercepts[i].as_double();
		}

		auto featureMeans = cfg["featuremeans"].as_array();
		for (int i = 0; i < _featureMeans.size(); ++i)
		{
			_featureMeans(i) = featureMeans[i].as_double();
		}

		auto featureVars = cfg["featurevars"].as_array();
		for (int i = 0; i < _featureVars.size(); ++i)
		{
			_featureVars(i) = featureVars[i].as_double();
		}
		_featureStds = _featureVars.cwiseSqrt();

		auto weights = cfg["weights"].as_array();
		for (int i = 0; i < _weights.size(); ++i)
		{
			_weights(i) = weights[i].as_integer<int>();
		}

		_starts.setZero();
		for (int i = 0; i < _starts.size(); ++i)
		{
			for (int j = 0; j < i; ++j)
			{
				_starts(i) += _weights(j);
			}
		}
		_ends = _weights + _starts;

		return true;
	}
	catch (...)
	{
		return false;
	}
}

// 规定1是有信号，0是无信号
int FutureMM::SVMPredictor::predict(Matrix<double, Dynamic, 1> features_)
{
	auto standardizedFeatures = (features_ - _featureMeans).cwiseQuotient(_featureStds);

	Matrix<double, Dynamic, 1> kernels(_nVectors);
	switch (_kernelType)
	{
	case SVMKernelType::L:
		// <x,x'>
		kernels = _vectors * standardizedFeatures;
		break;
	case SVMKernelType::P:
		// (y<x,x'>+r)^d
		kernels = (_vectors * standardizedFeatures).unaryExpr([this](double x) { return pow(_kernelGamma * x + _kernelCoef, _kernelDegree); });
		break;
	case SVMKernelType::R:
		// exp(-y|x-x'|^2)
		kernels = (_vectors.rowwise() - standardizedFeatures.transpose()).rowwise().squaredNorm().unaryExpr([this](double x) { return exp(-_kernelGamma * x); });
		break;
	case SVMKernelType::S:
		// tanh(y<x,x'>+r)
		kernels = (_vectors * standardizedFeatures).unaryExpr([this](double x) { return tanh(_kernelGamma * x + _kernelCoef); });
		break;
	default:
		return 0;
	}

	if (_nClasses == 2)
	{
		return -(_coefficients * kernels)(0) + _intercepts(0) > 0 ? 0 : 1;
	}
	else
	{
		int* amounts = new int[_nClasses]();
		for (int i = 0, d = 0; i < _nRows; i++)
		{
			for (int j = i + 1; j < _nRows; j++)
			{
				double decision = 0.;
				for (int k = _starts(j); k < _ends(j); k++)
				{
					decision += kernels(k) * _coefficients(i, k);
				}
				for (int k = _starts(i); k < _ends(i); k++)
				{
					decision += kernels(k) * _coefficients(j - 1, k);
				}
				decision += _intercepts(d++);
				if (decision > 0)
				{
					amounts[i] += 1;
				}
				else
				{
					amounts[j] += 1;
				}
			}
		}

		int classVal = -1;
		int classIdx = -1;
		for (int i = 0; i < _nClasses; i++)
		{
			if (amounts[i] > classVal)
			{
				classVal = amounts[i];
				classIdx = i;
			}
		}

		delete[] amounts;

		return classIdx;
	}
}

bool FutureMM::MACDCalculator::initialize(int fastPeriod_, int slowPeriod_)
{
	if (fastPeriod_ == 0 || slowPeriod_ == 0)
	{
		return false;
	}

	_fastPeriod = fastPeriod_;
	_slowPeriod = slowPeriod_;

	_fastA = 2. / (_fastPeriod + 1);
	_slowA = 2. / (_slowPeriod + 1);

	clear();
	return true;
}

void FutureMM::MACDCalculator::clear()
{
	_fastEMA = 0.;
	_slowEMA = 0.;
	_DIF = 0.;
}

double FutureMM::MACDCalculator::update(double newData_)
{
	_fastEMA = (1. - _fastA) * _fastEMA + _fastA * newData_;
	_slowEMA = (1. - _slowA) * _slowEMA + _slowA * newData_;
	_DIF = _fastEMA - _slowEMA;

	return _DIF;
}

FutureMMStrategy::FutureMMStrategy(int id_, PriceSuggestor priceSuggester_, int portfolioId_,
	StrategyTypeId strategyTypeId_, bool isAlive_, StrategyStatus strategyStatus_, string const& parameters_,
	set<int> const& appliedInstruments_, string const& comments_, int level_, bool isQuotingStrategy_,
	bool useQuoteService_, bool isQuoteDeleteRequired_, bool beGrouped_, int groupId_, bool isAffinity) :
	Strategy(id_, priceSuggester_, portfolioId_, strategyTypeId_, isAlive_, strategyStatus_, parameters_, appliedInstruments_, comments_, level_,
		isQuotingStrategy_, useQuoteService_, isQuoteDeleteRequired_, beGrouped_, groupId_, isAffinity)
{
	setParameters(parameters_);
}

string FutureMMStrategy::getParameters() const
{
	stringstream ss;
	ss << _loss//0
		<< _delimeter << _edge//1
		<< _delimeter << _maxPos//2
		<< _delimeter << _validVolume//3
		<< _delimeter << _safeVolume//4
		<< _delimeter << _gamma//5
		<< _delimeter << _eta//6
		<< _delimeter << _hold//7 TODO直接使用instrument hold

		<< _delimeter << _isBetter//8

		<< _delimeter << _maxV//9
		<< _delimeter << _minEdge//10

		<< _delimeter << _useReverseOrder//11
		<< _delimeter << _reverseExceedTicks//12
		<< _delimeter << _reverseLastPeriods//13

		<< _delimeter << _useTakerMode//14 _isLevel1Mode

		<< _delimeter << _referLiquidityPauseTick//15
		<< _delimeter << _referLiquidityPausePeriod//16

		<< _delimeter << _stopFactor//17

		<< _delimeter << _useAutoCloseFlag//18
		<< _delimeter << _autoCloseSpreadTicks//19

		<< _delimeter << _handleManualTrade//20
		<< _delimeter << _useObligationStat//21
		<< _delimeter << _maxObligationTicks//22

		<< _delimeter << _useReverseOrderTargetPosition//23
		<< _delimeter << _reverseOrderTargetPosition//24

		<< _delimeter << _useSVMSignal//25
		<< _delimeter << _askSVMConfigFilename//26
		<< _delimeter << _bidSVMConfigFilename//27
		<< _delimeter << _fastMACDPeriod//28
		<< _delimeter << _slowMACDPeriod//29
		<< _delimeter << _SVMJoinVolume//30
		<< _delimeter << _useInvisibleOrder//31
		<< _delimeter << _timeOutWithOutMD//32
		<< _delimeter << _waitTimeWithMD//33
		<< _delimeter << _autoCancelTime//34
		<< _delimeter << _useInvisibleOrder2//35
		<< _delimeter << _autoCancelTime2//36
		<< _delimeter << _useReferPricing//37
		<< _delimeter << _alpha//38
		<< _delimeter << _deltaLimit//39
		<< _delimeter << _faderTick//40
		<< _delimeter << _fair_refer_calculator//41
		<< _delimeter << _use_refer_trade_info//42
		<< _delimeter << _edgeType//43
		<< _delimeter << _predict_refer_trend//44
		<< _delimeter << _refer_trend_volume//45
		<< _delimeter << _useAutoHedge//46
		<< _delimeter << _useConditionalReverse//47
		<< _delimeter << _postOnly//48
		<< _delimeter << _aggressiveFader; //49

	return ss.str();
}

void FutureMMStrategy::setParameters(string const& paramStr_)
{
	try
	{
		stringstream ss;
		ss.str(paramStr_);
		string value;
		getline(ss, value, _delimeter);
		if (!ss) return;
		_loss = stod(value);//0
		getline(ss, value, _delimeter);
		if (!ss) return;
		_edge = stod(value);//1
		getline(ss, value, _delimeter);
		if (!ss) return;
		_maxPos = stoi(value);//2
		getline(ss, value, _delimeter);
		if (!ss) return;
		_validVolume = stoi(value);//3
		getline(ss, value, _delimeter);
		if (!ss) return;
		_safeVolume = stoi(value);//4
		getline(ss, value, _delimeter);
		if (!ss) return;
		_gamma = stod(value);//5
		getline(ss, value, _delimeter);
		if (!ss) return;
		_eta = stod(value);//6
		getline(ss, value, _delimeter);
		if (!ss) return;
		//_hold = stoi(value);//7
		getline(ss, value, _delimeter);
		if (!ss) return;
		_isBetter = stoi(value);//8

		getline(ss, value, _delimeter);
		if (!ss) return;
		_maxV = stoi(value);//9
		getline(ss, value, _delimeter);
		if (!ss) return;
		_minEdge = stoi(value);//10

		getline(ss, value, _delimeter);
		if (!ss) return;
		_useReverseOrder = stod(value);//11
		getline(ss, value, _delimeter);
		if (!ss) return;
		_reverseExceedTicks = stoi(value);//12
		getline(ss, value, _delimeter);
		if (!ss) return;
		_reverseLastPeriods = stoi(value);//13

		getline(ss, value, _delimeter);
		if (!ss) return;
		_useTakerMode = stoi(value);//14 _isLevel1Mode

		getline(ss, value, _delimeter);
		if (!ss) return;
		_referLiquidityPauseTick = stoi(value);//15
		getline(ss, value, _delimeter);
		if (!ss) return;
		_referLiquidityPausePeriod = stoi(value);//16

		getline(ss, value, _delimeter);
		if (!ss) return;
		_stopFactor = stod(value);//17

		getline(ss, value, _delimeter);
		if (!ss) return;
		_useAutoCloseFlag = stoi(value);//18
		getline(ss, value, _delimeter);
		if (!ss) return;
		_autoCloseSpreadTicks = stoi(value);//19

		getline(ss, value, _delimeter);
		if (!ss) return;
		//_handleManualTrade = stoi(value);//20
		_handleManualTrade = 1;
		getline(ss, value, _delimeter);
		if (!ss) return;
		_useObligationStat = stoi(value);//21
		getline(ss, value, _delimeter);
		if (!ss) return;
		_maxObligationTicks = stoi(value);//22

		getline(ss, value, _delimeter);
		if (!ss) return;
		_useReverseOrderTargetPosition = stoi(value);//23
		getline(ss, value, _delimeter);
		if (!ss) return;
		_reverseOrderTargetPosition = stoi(value);//24

		getline(ss, value, _delimeter);
		if (!ss) return;
		_useSVMSignal = stoi(value);//25
		getline(ss, value, _delimeter);
		if (!ss) return;
		_askSVMConfigFilename = value;//26
		getline(ss, value, _delimeter);
		if (!ss) return;
		_bidSVMConfigFilename = value;//27
		getline(ss, value, _delimeter);
		if (!ss) return;
		_fastMACDPeriod = stoi(value);//28
		getline(ss, value, _delimeter);
		if (!ss) return;
		_slowMACDPeriod = stoi(value);//29
		getline(ss, value, _delimeter);
		if (!ss) return;
		_SVMJoinVolume = stoi(value);//30

		getline(ss, value, _delimeter);
		if (!ss) return;
		_useInvisibleOrder = stoi(value);//31
		getline(ss, value, _delimeter);
		if (!ss) return;
		_timeOutWithOutMD = stoi(value);//32
		getline(ss, value, _delimeter);
		if (!ss) return;
		_waitTimeWithMD = stoi(value);//33
		getline(ss, value, _delimeter);
		if (!ss) return;
		_autoCancelTime = stoi(value);//34
		getline(ss, value, _delimeter);
		if (!ss) return;
		_useInvisibleOrder2 = stoi(value);//35
		getline(ss, value, _delimeter);
		if (!ss) return;
		_autoCancelTime2 = stoi(value);//36
		getline(ss, value, _delimeter);
		if (!ss) return;

		//_useReferPricing = stoi(value);//37
		_useReferPricing = 1;
		getline(ss, value, _delimeter);
		if (!ss) return;
		_alpha = stod(value);//38
		getline(ss, value, _delimeter);
		if (!ss) return;
		_deltaLimit = stoi(value);//39
		getline(ss, value, _delimeter);
		if (!ss) return;
		_faderTick = stod(value);//40
		getline(ss, value, _delimeter);
		if (!ss) return;
		_fair_refer_calculator = stoi(value);//41
		getline(ss, value, _delimeter);
		if (!ss) return;
		_use_refer_trade_info = stoi(value);//42
		getline(ss, value, _delimeter);
		if (!ss) return;
		_edgeType = stoi(value);//43
		getline(ss, value, _delimeter);
		if (!ss) return;
		_predict_refer_trend = stoi(value);//44
		getline(ss, value, _delimeter);
		if (!ss) return;
        _refer_trend_volume = stoi(value); // 45
		getline(ss, value, _delimeter);
		if (!ss) return;
		_useAutoHedge = stoi(value); // 46
		getline(ss, value, _delimeter);
		if (!ss) return;
		_useConditionalReverse = stoi(value); // 47
		getline(ss, value, _delimeter);
		if (!ss) return;
		_postOnly = stoi(value); // 48
		getline(ss, value, _delimeter);
		if (!ss) return;
		_aggressiveFader = stoi(value); // 49
		sanityCheck();
	}
	catch (exception const& e)
	{
		STRATEGY_ASYNC_LOG_ERROR(_logger, "读取参数时出错:", e.what());
	}
	catch (...)
	{
		STRATEGY_ASYNC_LOG_ERROR(_logger, "读取参数时出错:无");
	}
}

void FutureMMStrategy::setQuickParameters(string const& paramStr_)
{
	try
	{
		stringstream ss;
		ss.str(paramStr_);
		string value;
		getline(ss, value, _delimeter);
		if (!ss) return;
		_loss = stod(value);//0
		getline(ss, value, _delimeter);
		if (!ss) return;
		_edge = stod(value);//1
		getline(ss, value, _delimeter);
		if (!ss) return;
		_maxPos = stoi(value);//2
		getline(ss, value, _delimeter);
		if (!ss) return;
		_validVolume = stoi(value);//3
		getline(ss, value, _delimeter);
		if (!ss) return;
		_safeVolume = stoi(value);//4
		getline(ss, value, _delimeter);
		if (!ss) return;
		_gamma = stod(value);//5
		getline(ss, value, _delimeter);
		if (!ss) return;
		_eta = stod(value);//6
		getline(ss, value, _delimeter);
		if (!ss) return;
		//_hold = stoi(value);//7
		getline(ss, value, _delimeter);
		if (!ss) return;
		_isBetter = stoi(value);//8

		getline(ss, value, _delimeter);
		if (!ss) return;
		_maxV = stoi(value);//9
		getline(ss, value, _delimeter);
		if (!ss) return;
		_minEdge = stoi(value);//10

		getline(ss, value, _delimeter);
		if (!ss) return;
		_useReverseOrder = stod(value);//11
		getline(ss, value, _delimeter);
		if (!ss) return;
		_reverseExceedTicks = stoi(value);//12
		getline(ss, value, _delimeter);
		if (!ss) return;
		_reverseLastPeriods = stoi(value);//13

		getline(ss, value, _delimeter);
		if (!ss) return;
		_useTakerMode = stoi(value);//14 _isLevel1Mode

		getline(ss, value, _delimeter);
		if (!ss) return;
		_referLiquidityPauseTick = stoi(value);//15
		getline(ss, value, _delimeter);
		if (!ss) return;
		_referLiquidityPausePeriod = stoi(value);//16

		getline(ss, value, _delimeter);
		if (!ss) return;
		_stopFactor = stod(value);//17

		getline(ss, value, _delimeter);
		if (!ss) return;
		_useAutoCloseFlag = stoi(value);//18
		getline(ss, value, _delimeter);
		if (!ss) return;
		_autoCloseSpreadTicks = stoi(value);//19

		getline(ss, value, _delimeter);
		if (!ss) return;
		//_handleManualTrade = stoi(value);//20
		_handleManualTrade = 1;
		getline(ss, value, _delimeter);
		if (!ss) return;
		_useObligationStat = stoi(value);//21
		getline(ss, value, _delimeter);
		if (!ss) return;
		_maxObligationTicks = stoi(value);//22

		getline(ss, value, _delimeter);
		if (!ss) return;
		_useReverseOrderTargetPosition = stoi(value);//23
		getline(ss, value, _delimeter);
		if (!ss) return;
		_reverseOrderTargetPosition = stoi(value);//24

		getline(ss, value, _delimeter);//25
		getline(ss, value, _delimeter);//26
		getline(ss, value, _delimeter);//27
		getline(ss, value, _delimeter);
		if (!ss) return;
		_fastMACDPeriod = stoi(value);//28
		getline(ss, value, _delimeter);
		if (!ss) return;
		_slowMACDPeriod = stoi(value);//29
		getline(ss, value, _delimeter);
		if (!ss) return;
		_SVMJoinVolume = stoi(value);//30

		getline(ss, value, _delimeter);
		if (!ss) return;
		_useInvisibleOrder = stoi(value);//31
		getline(ss, value, _delimeter);
		if (!ss) return;
		_timeOutWithOutMD = stoi(value);//32
		getline(ss, value, _delimeter);
		if (!ss) return;
		_waitTimeWithMD = stoi(value);//33
		getline(ss, value, _delimeter);
		if (!ss) return;
		_autoCancelTime = stoi(value);//34
		getline(ss, value, _delimeter);
		if (!ss) return;
		_useInvisibleOrder2 = stoi(value);//35
		getline(ss, value, _delimeter);
		if (!ss) return;
		_autoCancelTime2 = stoi(value);//36
		getline(ss, value, _delimeter);
		if (!ss) return;

		//_useReferPricing = stoi(value);//37
		_useReferPricing = 1;
		getline(ss, value, _delimeter);
		if (!ss) return;
		_alpha = stod(value);//38
		getline(ss, value, _delimeter);
		if (!ss) return;
		_deltaLimit = stoi(value);//39
		getline(ss, value, _delimeter);
		if (!ss) return;
		_faderTick = stod(value);//40
		getline(ss, value, _delimeter);
		if (!ss) return;
		_fair_refer_calculator = stoi(value);//41
		getline(ss, value, _delimeter);
		if (!ss) return;
		_use_refer_trade_info = stoi(value);//42
		getline(ss, value, _delimeter);
		if (!ss) return;
		_edgeType = stoi(value);//43
		getline(ss, value, _delimeter);
		if (!ss) return;
		_predict_refer_trend = stoi(value);//44
		getline(ss, value, _delimeter);
		if (!ss) return;
        _refer_trend_volume = stoi(value); // 45
		getline(ss, value, _delimeter);
		if (!ss) return;
		_useAutoHedge = stoi(value); // 46
		getline(ss, value, _delimeter);
		if (!ss) return;
		_useConditionalReverse = stoi(value); // 46
		getline(ss, value, _delimeter);
		if (!ss) return;
		_postOnly = stoi(value); // 48
		getline(ss, value, _delimeter);
		if (!ss) return;
		_aggressiveFader = stoi(value); // 49
		
		sanityCheck();
	}
	catch (exception const& e)
	{
		STRATEGY_ASYNC_LOG_ERROR(_logger, "读取快速参数时出错:", e.what());
	}
	catch (...)
	{
		STRATEGY_ASYNC_LOG_ERROR(_logger, "读取快速参数时出错:无");
	}
}

void FutureMMStrategy::sanityCheck()
{
	if (_useAutoHedge && _pInstrument && _pBaseInstrument && _pInstrument== _pBaseInstrument)
	{
		std::string str = "多策略正在对冲同一标的";
		sendAlarmMessage(str);
	}
}

bool FutureMMStrategy::initStrategyJobs()
{
	if (_appliedInstruments.size() != 1)
	{
		STRATEGY_ASYNC_LOG_ERROR(_logger, "应用合约多于一个！");
		return false;
	}

	if (_useSVMSignal)
	{
		if (!_askPredictor.initialize(_askSVMConfigFilename))
		{
			STRATEGY_ASYNC_LOG_ERROR(_logger, "SVM: askPredictor初始化失败！");
			return false;
		}
		if (!_bidPredictor.initialize(_bidSVMConfigFilename))
		{
			STRATEGY_ASYNC_LOG_ERROR(_logger, "SVM: bidPredictor初始化失败！");
			return false;
		}
		_askFeatures.resize(_askPredictor.getNFeatures());
		_bidFeatures.resize(_bidPredictor.getNFeatures());
		if (!_askMACD.initialize(_fastMACDPeriod, _slowMACDPeriod))
		{
			STRATEGY_ASYNC_LOG_ERROR(_logger, "SVM: askMACD初始化失败！");
			return false;
		}
		if (!_bidMACD.initialize(_fastMACDPeriod, _slowMACDPeriod))
		{
			STRATEGY_ASYNC_LOG_ERROR(_logger, "SVM: bidMACD初始化失败！");
			return false;
		}
	}

	_SVMSignal = 0;
	_isSVMSignalChanging = false;

	estimatedCardTime = getNowTimeNs();

    _isTradingStatus = true;

	Feed feed;
	while(_feedQueue.try_dequeue(feed));

	while (_tradeFeedQueueOtherPortfolio.try_dequeue(feed));

	OrderService::getInstance().registerTradeListener(this);

	auto instruments = InstrumentManager::getInstance().getInstruments();
	for (auto index : _appliedInstruments)
	{
		auto pInstrument = &instruments[index];
		_pInstrument = pInstrument;
		// 适配dev分支
		if (pInstrument->pExpiry && pInstrument->pExpiry->pBaseInstrument)
		{
			_pBaseInstrument = pInstrument->pExpiry->pBaseInstrument;
			_referUpperLimit = _pBaseInstrument->upperLimit;
			_referLowerLimit = _pBaseInstrument->lowerLimit;
		}
		else
		{
			_pBaseInstrument = nullptr;
		}
		// 适配dev分支 end

		sanityCheck();

		_tick = _pInstrument->minimumTick;
		_mu = _pInstrument->instrumentMultiplier;
		_makerUpperLimit = _pInstrument->upperLimit;
		_makerLowerLimit = _pInstrument->lowerLimit;

		_pPreQuote = nullptr;
		_pQuote = nullptr;
		_pHedgeOrder = nullptr;
		_pBidOrder = nullptr;
		_pAskOrder = nullptr;

		_mFair.reset();
		_mAsk.reset();
		_mBid.reset();

		_isQuoting = true;
		_pauseCount = -1;
		_adjust = 1;
		_stdEdge = _tick;

		_riskMapCache.clear();
		RiskService::getInstance().registerRiskListener(this);
		processRisks();
		RiskService::getInstance().unregisterRiskListener(this);
		
		for (auto& pair : _riskMapCache)
		{
			STRATEGY_ASYNC_LOG_DEBUG(_logger, "riskMapCache", pair.second);
		}
		
		auto& risk = _riskMapCache[_pInstrument->instrumentId];
		_net = risk.longPosition - risk.shortPosition;
		_isAvgInitialized = _net != 0 ? false : true;
		_avg = 0.;
		_pnl = 0.;
		_fair = 0.;
        _fair_refer = 0.;
		_cumPnl = 0.;
		_realPnl = 0;
		_maxLoss = _loss;
		_newPnl = 0.;

		lastMaker = FutureMM::LastPoint(); 
		lastRefer = FutureMM::LastPoint();
        maker.clear();
        refer.clear();

		_bidP = 0;
		_askP = 0;
		_stop = 0.;
        _hold = _pInstrument->hold;

		_obligationArray.fill(0);
		_obligationTicks = 0;
		_obligationStartTime = steady_clock::now();

		_reverseOrderModeFlag = false;
		_isReverseOrderSent = false;
		_reverseLastPeriodsCount = 0;

		_isAutoCloseMode = false;

		_tradedInTick = false;
		_newEventFlag = false;
		_rCount = 0;
		_ewmaCount = 0;
		_ewma = NAN;
        _pos_adjust_bid = 0.0;
        _pos_adjust_ask = 0.0;
        
		_fair_refer_on_trade_flag = false;
        _fair_refer_trade_4quoting = false;
		_refer_trade_after_firstPack = false;

        _spread = 0;
        _isMakerChanging = false;
        _isReferChanging = false;
	    _revBidP = NAN;
        _revAskP = NAN;
	    _revBidV = 0;
        _revAskV = 0;
	    _reverseSide = LONG_SHORT_UNINITIALIZED;

	    _basis = NAN;
	    _onTheoPrice = false;

	    _theto = 0.0;

	    _predict_direction = 0;

	    _basis_short = 0.0;
	    _basis_long = 0.0;

        _request_byEvent_count = 0;
        
        _pQuoteBidQueueItem = -1;
        _pQuoteAskQueueItem = -1;


		_reverseOrderList.clear();

        STRATEGY_ASYNC_MKV_LOG_START(_logger);
        STRATEGY_ASYNC_MKV_LOG_ADD(string("maker:") + _pInstrument->instrumentId + ", refer:" + (_pBaseInstrument ? _pBaseInstrument->instrumentId : "") + ",tick", _tick);
        STRATEGY_ASYNC_MKV_LOG_ADD("mu", _mu);
        STRATEGY_ASYNC_MKV_LOG_END("init");
	}

	_marketDataReader.readLast();
    _currentTriggerEvent = TriggerEvent::MM;
	return true;
}

bool FutureMMStrategy::cleanUpStrategyJobs()
{
	STRATEGY_ASYNC_LOG_INFO(_logger, "Start Deleting Orders...");
	_lastStopStrategyTime = system_clock::now();
	++_stopStrategyCount;
	Feed feed;
	while (_feedQueue.try_dequeue(feed))
	{
		std::visit([this](auto&& arg){processMessage(arg);}, feed);
	}

    _currentTriggerEvent = TriggerEvent::CleanUp;
    _eventTriggerTime = getNowTimeNs();

    auto ret = doCancelAll();
    if (!ret)
    {
        this_thread::sleep_for(10ms);
		Feed feed;
		while (_feedQueue.try_dequeue(feed))
		{
			std::visit([this](auto&& arg){processMessage(arg);}, feed);
		}

        _currentTriggerEvent = TriggerEvent::CleanUp;
        _eventTriggerTime = getNowTimeNs();
        ret = doCancelAll();
    }

    if (ret)
    {
        STRATEGY_ASYNC_LOG_INFO(_logger, "Finish Deleting Orders...");

        _orderFeedsByInternalOrderId.clear();
        STRATEGY_ASYNC_LOG_INFO(_logger, "Finish Clearing OrderMap...");
        _quoteFeedsByInternalQuoteId.clear();
        STRATEGY_ASYNC_LOG_INFO(_logger, "Finish Clearing QuoteMap...");
        OrderService::getInstance().unregisterTradeListener(this);
        STRATEGY_ASYNC_LOG_INFO(_logger, "Finish Cleaning-up...");
    }

	if (_pInstrument)
	{
		DatabaseManager::getInstance().updateInstrument(*_pInstrument);
	}
	if (_pBaseInstrument)
	{
		DatabaseManager::getInstance().updateInstrument(*_pBaseInstrument);
	}
    return ret;
}

FutureMM::PriceVolume FutureMMStrategy::getBid5(FutureMM::TransferedMarketData quote, VolumeType bid_volume, double away_price)
{
	FutureMM::PriceVolume ret;
	//按照bid_volume来数档位，数不到的话bid5-away_price，卖1没有量的话，就是NAN
	ret.price = quote.bid_volume[0] > 0 ? quote.bid_price[0] : NAN;
	ret.volume = quote.bid_volume[0];
	bid_volume -= quote.bid_volume[0];
	int i = 1;
	while (bid_volume > 0 && i < 5)
	{
		ret.price = quote.bid_volume[i] > 0 ? quote.bid_price[i] : ret.price;
		ret.volume += quote.bid_volume[i];
		bid_volume -= quote.bid_volume[i];
		i++;
	}
	if (bid_volume > 0)
	{
		ret.price -= away_price;
	}
	return ret;
}

FutureMM::PriceVolume FutureMMStrategy::getAsk5(FutureMM::TransferedMarketData quote, VolumeType ask_volume, double away_price)
{
	FutureMM::PriceVolume ret;
	//按照ask_volume来数档位，数不到的话ask5+away_price，卖1没有量的话，就是NAN
	ret.price = quote.ask_volume[0] > 0 ? quote.ask_price[0] : NAN;
	ret.volume = quote.ask_volume[0];
	ask_volume -= quote.ask_volume[0];
	int i = 1;
	while (ask_volume > 0 && i<5)
	{
		ret.price = quote.ask_volume[i] > 0 ? quote.ask_price[i] : ret.price;
		ret.volume += quote.ask_volume[i];
		ask_volume -= quote.ask_volume[i];
		i++;
	}
	if (ask_volume > 0)
	{
		ret.price += away_price;
	}
	return ret;
}

FutureMM::FadeVolume FutureMMStrategy::getFadeVolume(VolumeType net_, double gamma_)
{
	VolumeType maxPos = _maxPos;
	FutureMM::FadeVolume ret;
	if (net_ > 0)
	{
		if (net_ >= 0.6 * maxPos)
		{
			//ret.askFade = -round(gamma_*net_);
			ret.bidFade = round(3 * gamma_ * net_);
		}
		else
		{
			//ret.askFade = -round(0.5*gamma_*net_);
			ret.bidFade = round(gamma_ * net_);
		}
	}
	else if (net_ < 0)
	{
		if (net_ <= -0.6 * maxPos)
		{
			ret.askFade = -round(3 * gamma_ * net_);
			//ret.bidFade = round(gamma_*net_);
		}
		else
		{
			ret.askFade = -round(gamma_ * net_);
			//ret.bidFade = round(0.5*gamma_*net_);
		}
	}
	return ret;
}

double FutureMMStrategy::getFairPrice(double lastP, double askP, double bidP, double edgeP)
{
	double fair = lastP;
	if (askP > 0 && bidP > 0)
	{
		if (askP - bidP <= edgeP)
		{
			fair = 0.5 * (askP + bidP);
		}
		else
		{
			if (lastP > askP)
			{
				fair = askP;
			}
			if (lastP < bidP)
			{
				fair = bidP;
			}
		}
	}
	return fair;
}

int FutureMMStrategy::getCumulativeAskVolume(FutureMM::TransferedMarketData marketData, PriceType tradedPrice)
{
    int vol = 0;
    int i = 0;
    while (i < 5) {
        vol = vol + marketData.ask_volume[i];
        if (marketData.ask_price[i] >= tradedPrice) {
            break;
        }
        i++;
    }
    return vol;
}

int FutureMMStrategy::getCumulativeBidVolume(FutureMM::TransferedMarketData marketData, PriceType tradedPrice)
{
    int vol = 0;
    int i = 0;
    while (i < 5) {
        vol = vol + marketData.bid_volume[i];
        if (marketData.bid_price[i] <= tradedPrice) {
            break;
        }
        i++;
    }
    return vol;
}

void FutureMMStrategy::getBidQueueRank(FutureMM::TransferedMarketData oldMarketData,
										FutureMM::TransferedMarketData newMarketData,
										Quote* quote_,
										Order* _pBidOrder,
										int &rank,
										int &cumulativeRank)
{
	PriceType price;
	VolumeType volumeResidual;
	int newCumRank = 0;
	if (quote_)
	{
		price = quote_->bidSide.price;
		volumeResidual = quote_->bidSide.volumeOriginalTotal - quote_->bidSide.volumeTraded;
	}
	else if (_pBidOrder)
	{
		//order表
		price = _pBidOrder->price;
		volumeResidual = _pBidOrder->volumeOriginalTotal - _pBidOrder->volumeTraded;
	}
	else
	{
		//空指针
		return;
	}

    if ((quote_ && quote_->quoteStatus == PENDING_ADD) || (_pBidOrder && _pBidOrder->orderStatus == PENDING_ADD))
	{
		//还没在场, TODO区分大商所imply volume
        int i = 0;
        while (i < 5)
		{
            if (oldMarketData.bid_price[i] < price)
			{
                break;
            }
			newCumRank = newCumRank + oldMarketData.bid_volume[i];
            i++;
        }
		rank = (i>0&&oldMarketData.bid_price[i-1]==price)? oldMarketData.bid_volume[i-1] : 0;  //TODO 判断是不是price
		cumulativeRank = newCumRank;
        return;
    }
    else
	{
		//已经在场，需要排除自己
        int i = 0;
        while (i < 5)
		{
            if (newMarketData.bid_price[i] < price)
			{
                break;
            }
			newCumRank = newCumRank + newMarketData.bid_volume[i];
            i++;
        }

		int newRank = 0;
		if ( i > 0 && newMarketData.bid_price[i-1] == price)
		{
			newRank = newMarketData.bid_volume[i-1] - volumeResidual; 
			newCumRank = newCumRank - newMarketData.bid_volume[i-1];

			newRank = min(newRank, rank); //新老orderbook位置对比

			if (i == 1)
			{
				//best price
				int dv = newMarketData.volume - oldMarketData.volume;
				int dt = newMarketData.turnover - oldMarketData.turnover;
				double average_p = dv > 0 ? dt / dv / _mu : 0.0;
				double buy_sell_rate = 0.5;

				if (oldMarketData.ask_price[0] == oldMarketData.bid_price[0])
				{
					buy_sell_rate = 0.5;
				}
				else
				{
					buy_sell_rate = max(min((average_p - oldMarketData.bid_price[0]) / (oldMarketData.ask_price[0] - oldMarketData.bid_price[0]), 1.0), 0.0);
				}

				double sell_volume = dv * (1 - buy_sell_rate);
				if (rank - newRank < sell_volume) {
					newRank = int(rank - sell_volume);
				}
			}

			newRank = max(0, newRank);
			newCumRank = newCumRank + newRank;
			rank = newRank;
			cumulativeRank = newCumRank;
			return;
		}
		//i==0 不可能， newMarketData.bid_price[i-1] != price , 挂单价格出了orderbook，不更新 newRank，newCumRank
		return;
    }
}

void FutureMMStrategy::getAskQueueRank(FutureMM::TransferedMarketData oldMarketData,FutureMM::TransferedMarketData newMarketData, Quote* quote_, Order* _pAskOrder, int& rank, int& cumulativeRank)
{
	PriceType price;
	VolumeType volumeResidual;
	int newCumRank = 0;
	if (quote_) {
		price = quote_->askSide.price;
		volumeResidual = quote_->askSide.volumeOriginalTotal - quote_->askSide.volumeTraded;
	}
	else if (_pAskOrder) { //order表
		price = _pAskOrder->price;
		volumeResidual = _pAskOrder->volumeOriginalTotal - _pAskOrder->volumeTraded;
	}
	else { //空指针
		return;
	}
    
    if ((quote_&&quote_->quoteStatus==PENDING_ADD) || (_pAskOrder&& _pAskOrder->orderStatus== PENDING_ADD)) {//还没在场, TODO区分大商所imply volume
        int i = 0;
        while (i < 5) {
            if (oldMarketData.ask_price[i] > price) {
                break;
            }
			newCumRank = newCumRank + oldMarketData.ask_volume[i];
            i++;
        }
		rank = (i > 0 &&  oldMarketData.ask_price[i - 1]==price) ? oldMarketData.ask_volume[i - 1] : 0;
		cumulativeRank = newCumRank;
        return;
    }
    
    else{ //已经在场，需要排除自己
        int i = 0;
        while (i < 5) {
            if (newMarketData.ask_price[i] > price) {
                break;
            }
			newCumRank = newCumRank + newMarketData.ask_volume[i];
            i++;
        }
		int newRank = 0;
		if (i > 0 && newMarketData.ask_price[i - 1] == price) {
			newRank = newMarketData.ask_volume[i - 1] - volumeResidual;
			newCumRank = newCumRank - newMarketData.ask_volume[i - 1];

			newRank = min(newRank, rank); //新老orderbook位置对比

			if (i == 1) { //best price
				int dv = newMarketData.volume - oldMarketData.volume;
				int dt = newMarketData.turnover - oldMarketData.turnover;
				double average_p = dv > 0 ? dt / dv / _mu : 0.0;
				double buy_sell_rate = 0.5;

				if (oldMarketData.ask_price[0] == oldMarketData.bid_price[0])
				{
					buy_sell_rate = 0.5;
				}
				else
				{
					buy_sell_rate = max(min((average_p - oldMarketData.bid_price[0]) / (oldMarketData.ask_price[0] - oldMarketData.bid_price[0]), 1.0), 0.0);
				}

				double buy_volume = dv * buy_sell_rate;
				//double sell_volume = dv * (1 - buy_sell_rate);
				if (rank - newRank < buy_volume) {
					newRank = int(rank - buy_volume);
				}
			}

			newRank = max(0, newRank);
			newCumRank = newCumRank + newRank;
			rank = newRank;
			cumulativeRank = newCumRank;
			return;
		}
		//i==0 不可能， newMarketData.bid_price[i-1] != price , 挂单价格出了orderbook，不更新 newRank，newCumRank
		return;
    }
}

void FutureMMStrategy::checkConditionalReverse(FutureMM::MMTrade trade_)
{
	if (trade_.triggerEvent != TriggerEvent::MM && trade_.triggerEvent != TriggerEvent::fairTradedMM) {
		return; //只反手MM fairTradedMM 的做市成交， TODO 适用一个portfolio报双层单
	}
		
	if (_useQuote && _pQuote) { //目前有_pQuote 在途才适用
		if (_isQuoteDeleteRequired) { //判断撤单失败， TODO hedge中的撤单也要考虑
			if (trade_.strategyLocalId == _lastDeletingStrategyLocalId) {
				Order hedgeOrder;
				strcpy(hedgeOrder.comments, "DelFailHdg");
                hedgeOrder.createTriggerEvent = TriggerEvent::DelFailHdg;
				hedgeOrder.volumeOriginalTotal = trade_.volume;
				hedgeOrder.price = trade_.price;
				hedgeOrder.longShort = trade_.longShort == LongShort::LONG_ ? LongShort::SHORT_ : LongShort::LONG_;
				_reverseOrderList.push_back(hedgeOrder);
				//sendMonoOrder(_pInstrument, price, longShort, volume, FAK, _comments);
				_isQuoting = false;
				_pauseCount = _rCount; //暂停一个tick报价
				//STRATEGY_LOG_INFO(_logger, "DelFailHdg price:" << hedgeOrder.price << "volume:" << hedgeOrder.volumeOriginalTotal << "longShort" << hedgeOrder.longShort);
                
                STRATEGY_ASYNC_MKV_LOG_START(_logger);
                STRATEGY_ASYNC_MKV_LOG_ADD("price", hedgeOrder.price);
                STRATEGY_ASYNC_MKV_LOG_ADD("volume", hedgeOrder.volumeOriginalTotal);
                STRATEGY_ASYNC_MKV_LOG_ADD("longShort", hedgeOrder.longShort);
                STRATEGY_ASYNC_MKV_LOG_END("DelFailHdg");
				return;
			}
		}
		else { //判断顶单失败
			if (trade_.strategyLocalId != _pQuote->strategyLocalId) { //已经更新了_pQuote
				switch (trade_.longShort)
				{
				case LongShort::LONG_:
					if (trade_.price > _pQuote->bidSide.price) { //bid成交比预期quote高
						Order hedgeOrder;
						strcpy(hedgeOrder.comments, "QtFailHdg");
                        hedgeOrder.createTriggerEvent = TriggerEvent::QtFailHdg;
						hedgeOrder.volumeOriginalTotal = trade_.volume;
						hedgeOrder.price = trade_.price;
						hedgeOrder.longShort = trade_.longShort == LongShort::LONG_ ? LongShort::SHORT_ : LongShort::LONG_;
						_reverseOrderList.push_back(hedgeOrder);
						//sendMonoOrder(_pInstrument, price, longShort, volume, FAK, _comments);
						_isQuoting = false;
						_pauseCount = _rCount; //暂停一个tick报价
						//STRATEGY_LOG_INFO(_logger, "QtFailHdg price:" << hedgeOrder.price << "volume:" << hedgeOrder.volumeOriginalTotal << "longShort" << hedgeOrder.longShort);

                        STRATEGY_ASYNC_MKV_LOG_START(_logger);
                        STRATEGY_ASYNC_MKV_LOG_ADD("price", hedgeOrder.price);
                        STRATEGY_ASYNC_MKV_LOG_ADD("volume", hedgeOrder.volumeOriginalTotal);
                        STRATEGY_ASYNC_MKV_LOG_ADD("longShort", hedgeOrder.longShort);
                        STRATEGY_ASYNC_MKV_LOG_END("QtFailHdg");
						return;
					}
					break;
				case LongShort::SHORT_:
					if (trade_.price < _pQuote->askSide.price) { //ask成交比预期quote低
						Order hedgeOrder;
						strcpy(hedgeOrder.comments, "QtFailHdg");
                        hedgeOrder.createTriggerEvent = TriggerEvent::QtFailHdg;
						hedgeOrder.volumeOriginalTotal = trade_.volume;
						hedgeOrder.price = trade_.price;
						hedgeOrder.longShort = trade_.longShort == LongShort::LONG_ ? LongShort::SHORT_ : LongShort::LONG_;
						_reverseOrderList.push_back(hedgeOrder);
						//sendMonoOrder(_pInstrument, price, longShort, volume, FAK, _comments);
						_isQuoting = false;
						_pauseCount = _rCount; //暂停一个tick报价
						//STRATEGY_LOG_INFO(_logger, "QtFailHdg price:" << hedgeOrder.price << "volume:" << hedgeOrder.volumeOriginalTotal << "longShort" << hedgeOrder.longShort);

                        STRATEGY_ASYNC_MKV_LOG_START(_logger);
                        STRATEGY_ASYNC_MKV_LOG_ADD("price", hedgeOrder.price);
                        STRATEGY_ASYNC_MKV_LOG_ADD("volume", hedgeOrder.volumeOriginalTotal);
                        STRATEGY_ASYNC_MKV_LOG_ADD("longShort", hedgeOrder.longShort);
                        STRATEGY_ASYNC_MKV_LOG_END("QtFailHdg");
						return;
					}
					break;
				default:
					break;
				}
			}
		}
	}
	else
	{
		//SHFE 非quote模式报单
		if ((trade_.strategyLocalId == _lastDeletingStrategyLocalBidId && trade_.longShort== LongShort::LONG_)
			||(trade_.strategyLocalId == _lastDeletingStrategyLocalAskId && trade_.longShort == LongShort::SHORT_))
			{
			Order hedgeOrder;
			strcpy(hedgeOrder.comments, "DelFailHdg");
            hedgeOrder.createTriggerEvent = TriggerEvent::DelFailHdg;
			hedgeOrder.volumeOriginalTotal = trade_.volume;
			hedgeOrder.price = trade_.price;
			hedgeOrder.longShort = trade_.longShort == LongShort::LONG_ ? LongShort::SHORT_ : LongShort::LONG_;
			_reverseOrderList.push_back(hedgeOrder);

			_isQuoting = false;
			_pauseCount = _rCount; //暂停一个tick报价

            STRATEGY_ASYNC_MKV_LOG_START(_logger);
            STRATEGY_ASYNC_MKV_LOG_ADD("price", hedgeOrder.price);
            STRATEGY_ASYNC_MKV_LOG_ADD("volume", hedgeOrder.volumeOriginalTotal);
            STRATEGY_ASYNC_MKV_LOG_ADD("longShort", hedgeOrder.longShort);
            STRATEGY_ASYNC_MKV_LOG_END("DelFailHdg");
			return;
		}
	}
	//Part 2 排队太后，模型失效，反手
	switch (trade_.longShort)
	{
	case LongShort::LONG_:
		if (_pQuoteBidQueueCum > _safeVolume)
		{
			//bid排队太靠后，成交则认为已经击穿，并且不会回复
			Order hedgeOrder;
			strcpy(hedgeOrder.comments, "QueueHdg");
            hedgeOrder.createTriggerEvent = TriggerEvent::QueueHdg;
			hedgeOrder.volumeOriginalTotal = trade_.volume;
			hedgeOrder.price = trade_.price;
			hedgeOrder.longShort = trade_.longShort == LongShort::LONG_ ? LongShort::SHORT_ : LongShort::LONG_;
			_reverseOrderList.push_back(hedgeOrder);

			_isQuoting = false;
			_pauseCount = _rCount; //暂停一个tick报价

            STRATEGY_ASYNC_MKV_LOG_START(_logger);
            STRATEGY_ASYNC_MKV_LOG_ADD("price", hedgeOrder.price);
            STRATEGY_ASYNC_MKV_LOG_ADD("volume", hedgeOrder.volumeOriginalTotal);
            STRATEGY_ASYNC_MKV_LOG_ADD("longShort", hedgeOrder.longShort);
            STRATEGY_ASYNC_MKV_LOG_END("QueueHdg");
			return;
		}
		break;
	case LongShort::SHORT_:
		if (_pQuoteAskQueueCum > _safeVolume) { //ask排队太靠后,成交则认为已经击穿，并且不会回复
			Order hedgeOrder;
			strcpy(hedgeOrder.comments, "QueueHdg");
            hedgeOrder.createTriggerEvent = TriggerEvent::QueueHdg;
			hedgeOrder.volumeOriginalTotal = trade_.volume;
			hedgeOrder.price = trade_.price;
			hedgeOrder.longShort = trade_.longShort == LongShort::LONG_ ? LongShort::SHORT_ : LongShort::LONG_;
			_reverseOrderList.push_back(hedgeOrder);
			//sendMonoOrder(_pInstrument, price, longShort, volume, FAK, _comments);
			_isQuoting = false;
			_pauseCount = _rCount; //暂停一个tick报价
			// STRATEGY_LOG_INFO(_logger, "QueueHdg price:" << hedgeOrder.price << "volume:" << hedgeOrder.volumeOriginalTotal << "longShort" << hedgeOrder.longShort);

            STRATEGY_ASYNC_MKV_LOG_START(_logger);
            STRATEGY_ASYNC_MKV_LOG_ADD("price", hedgeOrder.price);
            STRATEGY_ASYNC_MKV_LOG_ADD("volume", hedgeOrder.volumeOriginalTotal);
            STRATEGY_ASYNC_MKV_LOG_ADD("longShort", hedgeOrder.longShort);
            STRATEGY_ASYNC_MKV_LOG_END("QueueHdg");
			return;
		}
		break;
	default:
		break;
	}
}

void FutureMMStrategy::onMMTrade(FutureMM::MMTrade trade_)
{
	auto volume = trade_.volume;
	auto price = trade_.price;
	switch (trade_.longShort)
	{
	case LongShort::LONG_:
		if (_net >= 0)
		{
			_avg = (_net * _avg + volume * price) / (_net + volume);
		}
		else if (volume + _net > 0)
		{
			_avg = price;
		}
		_net += volume;
		_realPnl -= volume * price;
		break;
	case LongShort::SHORT_:
		if (_net <= 0)
		{
			_avg = (-_net * _avg + volume * price) / (-_net + volume);
		}
		else if (volume - _net > 0)
		{
			_avg = price;
		}
		_net -= volume;
		_realPnl += volume * price;
		break;
	default:
		break;
	}
    if (_useTakerMode&& _useReverseOrderTargetPosition){ //按照basis_long, basis_short 主力对冲, 可以不对冲
		switch (trade_.longShort)
		{
		case LongShort::LONG_:
			_comments = "RefHdg";
            _currentTriggerEvent = TriggerEvent::RefHdg;
			sendMonoOrder(_pBaseInstrument, (int)(price - _basis_long), LongShort::SHORT_, volume, GFD, _comments);
			break;
		case LongShort::SHORT_:
			_comments = "RefHdg";
            _currentTriggerEvent = TriggerEvent::RefHdg;
			sendMonoOrder(_pBaseInstrument, (int)(price - _basis_short), LongShort::LONG_, volume, GFD, _comments);
			break;
		default:
			break;
		}
    }
	//STRATEGY_LOG_INFO(_logger, "trade:," << trade_.price << "," << trade_.volume << "," << LONG_SHORT_NAMES[trade_.longShort] << ",Net:" << _net << ",Avg:" << _avg << ",_realPnl:" << _realPnl);

    STRATEGY_ASYNC_MKV_LOG_START(_logger);
    STRATEGY_ASYNC_MKV_LOG_ADD("p", trade_.price);
    STRATEGY_ASYNC_MKV_LOG_ADD("v", trade_.volume);
    STRATEGY_ASYNC_MKV_LOG_ADD("ls", trade_.longShort);
    STRATEGY_ASYNC_MKV_LOG_ADD("net", _net);
    STRATEGY_ASYNC_MKV_LOG_ADD("avg", _avg);
    STRATEGY_ASYNC_MKV_LOG_ADD("realPnl", _realPnl);
    STRATEGY_ASYNC_MKV_LOG_END("trade");

	modifyMarketDataByTrade(maker, trade_);
	if (_useConditionalReverse)
	{
		checkConditionalReverse(trade_);
	}
	if (_useReferPricing) {
		if (trade_.triggerEvent == TriggerEvent::MM || trade_.triggerEvent == TriggerEvent::fairTradedMM || trade_.triggerEvent == TriggerEvent::Manual)
		{
			switch (trade_.longShort)
			{
			case LongShort::LONG_:
				_pos_adjust_bid = _pos_adjust_bid - 1.0 * (_faderTick * trade_.volume) / _lots;  //买成交，bid往后退
				_pos_adjust_ask = _pos_adjust_ask - 1.0 * (_faderTick * trade_.volume) / _lots;  //卖成交，ask往前进
				break;
			case LongShort::SHORT_:
				_pos_adjust_bid = _pos_adjust_bid + 1.0 * (_faderTick * trade_.volume) / _lots;  //买成交，bid往前进
				_pos_adjust_ask = _pos_adjust_ask + 1.0 * (_faderTick * trade_.volume) / _lots;  //卖成交，ask往后退
				break;
			default:
				break;
			}
		}
		onTheoPricing(); //fader 位置变化
	}
}



void FutureMMStrategy::onReferTrade(const Trade& trade_)
{
	auto refer_trend_volume = _refer_trend_volume;
    
    STRATEGY_ASYNC_MKV_LOG_START(_logger);
    STRATEGY_ASYNC_MKV_LOG_ADD("p", trade_.tradedPrice);
    STRATEGY_ASYNC_MKV_LOG_ADD("v", trade_.volumeTraded);
    STRATEGY_ASYNC_MKV_LOG_ADD("ls", trade_.longShort);
    STRATEGY_ASYNC_MKV_LOG_ADD("maker_net", _net);
    STRATEGY_ASYNC_MKV_LOG_ADD("maker_avg", _avg);
    STRATEGY_ASYNC_MKV_LOG_ADD("maker_realPnl", _realPnl);
    STRATEGY_ASYNC_MKV_LOG_END("refer_trade");

	if (_useReferPricing &&  _use_refer_trade_info &&
            (trade_.triggerEvent == TriggerEvent::Manual || trade_.triggerEvent == TriggerEvent::RefDec || trade_.triggerEvent == TriggerEvent::secondConfirmationReverse || trade_.triggerEvent == TriggerEvent::secondConfirmation || trade_.triggerEvent == TriggerEvent::MM || trade_.triggerEvent == TriggerEvent::ModHdg))
            {
		 _fair_refer_on_trade_flag = true;
         _fair_refer_trade_4quoting = true;
		 if (_predict_refer_trend) //累计考虑，可进可退
		{
            int total_volume = 0;
			int total_volume_comfirmed = 0;
			if (trade_.longShort == LongShort::SHORT_) {
                for (int i=0; i<4; i++){
                    total_volume = total_volume + refer.ask_volume[i];
					if (total_volume > refer_trend_volume && _isQuoting) {
						_isQuoting = false;
						_pauseCount = _rCount + 1;
						STRATEGY_ASYNC_LOG_WARN(_logger, "refer large traded volume detected pause, check refer...");
					}
					if (trade_.tradedPrice == refer.ask_price[i]) {
						if (trade_.triggerEvent == TriggerEvent::secondConfirmation && ((total_volume_comfirmed + refer.ask_volume[i]) > refer_trend_volume) && refer.ask_volume[i + 1] < refer_trend_volume)
						{
							_fair_refer = refer.ask_price[i + 1];
							STRATEGY_ASYNC_LOG_WARN(_logger, "refer_trend_prediction, _fair_refer:", _fair_refer);
							_comments = "predict";
                            _currentTriggerEvent = TriggerEvent::predict;
							_predict_direction = 1;
							
						}
						else if ((total_volume_comfirmed > refer_trend_volume) && (refer.ask_volume[i] < refer_trend_volume))
						{	//TODO 改为推测的剩余量
							_fair_refer = refer.ask_price[i];
							STRATEGY_ASYNC_LOG_WARN(_logger, "refer_trend_prediction, _fair_refer:", _fair_refer);
							_comments = "predict";
                            _currentTriggerEvent = TriggerEvent::predict;
							_predict_direction = 1;
						}
						else {
							_fair_refer = trade_.tradedPrice;
							_comments = "fairTradedMM";
                            _currentTriggerEvent = TriggerEvent::fairTradedMM;
							_predict_direction = 0;
                            if (trade_.triggerEvent == TriggerEvent::Manual || trade_.triggerEvent == TriggerEvent::RefDec || trade_.triggerEvent == TriggerEvent::ModHdg)
                            {
                                _deltaProtect = _minEdge==1 ? 2 : 1; //可能由于行情延时，朝错误delta方向缩进
                            }
						}
						break; //挡位累加完毕
					}
					total_volume_comfirmed = total_volume_comfirmed + refer.ask_volume[i];
                }
			}
			else { //LONG
                for (int i=0; i<4; i++){
                    total_volume = total_volume + refer.bid_volume[i];
					if (total_volume > refer_trend_volume && _isQuoting) {
						_isQuoting = false;
						_pauseCount = _rCount + 1;
						STRATEGY_ASYNC_LOG_WARN(_logger, "refer large traded volume detected pause, check refer...");
					}

					if (trade_.tradedPrice == refer.bid_price[i]) {
						if (trade_.triggerEvent == TriggerEvent::secondConfirmation && ((total_volume_comfirmed + refer.bid_volume[i]) > refer_trend_volume) && refer.bid_volume[i + 1] < refer_trend_volume )
						{	//TODO 改为推测的剩余量
							_fair_refer = refer.bid_price[i+1];
							STRATEGY_ASYNC_LOG_WARN(_logger, "refer_trend_prediction, _fair_refer:", _fair_refer);
							_comments = "predict";
                            _currentTriggerEvent = TriggerEvent::predict;
							_predict_direction = -1;
						}
                        else if ((total_volume_comfirmed > refer_trend_volume) && (refer.bid_volume[i] < refer_trend_volume))
						{
							_fair_refer = refer.bid_price[i];
							STRATEGY_ASYNC_LOG_WARN(_logger, "refer_trend_prediction, _fair_refer:", _fair_refer);
							_comments = "predict";
                            _currentTriggerEvent = TriggerEvent::predict;
							_predict_direction = -1;
						}
						else {
							_fair_refer = trade_.tradedPrice;
							_comments = "fairTradedMM";
                            _currentTriggerEvent = TriggerEvent::fairTradedMM;
							_predict_direction = 0;
                            if (trade_.triggerEvent == TriggerEvent::Manual || trade_.triggerEvent == TriggerEvent::RefDec || trade_.triggerEvent == TriggerEvent::ModHdg)
                            {
								_deltaProtect = _minEdge == 1 ? -2 : -1; //可能由于行情延时，朝错误delta方向缩进
                            }
						}
						break; //挡位累加完毕
					}
					total_volume_comfirmed = total_volume_comfirmed + refer.bid_volume[i];
                }
			}
		}
		else {
			_fair_refer = trade_.tradedPrice;
			_comments = "fairTradedMM";
            _currentTriggerEvent = TriggerEvent::fairTradedMM;
            _predict_direction = 0;
            if (trade_.triggerEvent == TriggerEvent::Manual || trade_.triggerEvent == TriggerEvent::RefDec || trade_.triggerEvent == TriggerEvent::ModHdg)
            {
				if (trade_.longShort == LongShort::LONG_) 
				{
					_deltaProtect = _minEdge == 1 ? -2 : -1; //可能由于行情延时，朝错误delta方向缩进
				}
				else 
				{
					_deltaProtect = _minEdge == 1 ? 2 : 1; //可能由于行情延时，朝错误delta方向缩进
				}
            }
		}
		onFairRefer(); //refer trade , 修改_fair_refer
		onTheoPricing(); //重新定价
	}
}

void FutureMMStrategy::modifyMarketDataByTrade(FutureMM::TransferedMarketData& ret, const FutureMM::MMTrade& trade_)
{
	auto price = trade_.price;
	int i = 0;
	switch (trade_.longShort)
	{
	case LongShort::LONG_:
		while (i < 5) {
			if (ret.bid_price[i] < price) { //先找index
				break;
			}
			i++;
		}
		for (int j = 0; j < 5-i; j++) { //再修改orderbook
			ret.bid_price[j] = ret.bid_price[j + i];
			ret.bid_volume[j] = ret.bid_volume[j + i];
		}
		for (int j = 5-i; j < 5; j++){
			ret.bid_price[j] = NAN;
			ret.bid_volume[j] = 0;
		}
		break;
	case LongShort::SHORT_:
		while (i < 5) {
			if (ret.ask_price[i] > price) { //先找index
				break;
			}
			i++;
		}
		for (int j = 0; j < 5 - i; j++) { //再修改orderbook
			ret.ask_price[j] = ret.ask_price[j + i];
			ret.ask_volume[j] = ret.ask_volume[j + i];
		}
		for (int j = 5-i; j < 5; j++){
			ret.ask_price[j] = NAN;
			ret.ask_volume[j] = 0;
		}
		break;
	default:
		break;
	}
	//STRATEGY_LOG_INFO(_logger, "修改的ask行情: " << ::toString(ret.ask_price)
	//	<< "修改的bid行情: " << ::toString(ret.bid_price));
    STRATEGY_ASYNC_MKV_LOG_START(_logger);
    STRATEGY_ASYNC_MKV_LOG_ADD("ask p0", ret.ask_price[0]);
    STRATEGY_ASYNC_MKV_LOG_ADD("ask p1", ret.ask_price[1]);
    STRATEGY_ASYNC_MKV_LOG_ADD("ask p2", ret.ask_price[2]);
    STRATEGY_ASYNC_MKV_LOG_ADD("ask p3", ret.ask_price[3]);
    STRATEGY_ASYNC_MKV_LOG_ADD("ask p4", ret.ask_price[4]);
    STRATEGY_ASYNC_MKV_LOG_ADD("bid p0", ret.bid_price[0]);
    STRATEGY_ASYNC_MKV_LOG_ADD("bid p1", ret.bid_price[1]);
    STRATEGY_ASYNC_MKV_LOG_ADD("bid p2", ret.bid_price[2]);
    STRATEGY_ASYNC_MKV_LOG_ADD("bid p3", ret.bid_price[3]);
    STRATEGY_ASYNC_MKV_LOG_ADD("bid p4", ret.bid_price[4]);
    STRATEGY_ASYNC_MKV_LOG_END("修改的行情");

	_isOrderbookModified = true;
	// return ret;
}


bool FutureMMStrategy::sendQuote(Quote& quote_)
{
	STRATEGY_ASYNC_LOG_INFO(_logger, "sendQuote", quote_);
    if (NULL != quote_.pInstrument)
    {
        auto const& instrument = *quote_.pInstrument;
        quote_.timeOfMarketDataAtSend = instrument.marketDataRecvOriginTime;

        auto pExpiry = instrument.pExpiry;
        if (NULL != pExpiry)
        {
            auto pBaseIns = pExpiry->pBaseInstrument;
            if (NULL != pBaseIns && NULL != pBaseIns->pMarketData)
            {
                quote_.ommBaseInstrumentMdTime = pBaseIns->pMarketData->timeStamp;
                quote_.gatewayBaseInstrumentMdTime = pBaseIns->marketDataRecvOriginTime;
            }
        }
    }

    CreateQuoteRequest request;
    request.quote = quote_;
	STRATEGY_ASYNC_LOG_INFO(_logger, "sendQuoteIn", getNowTimeNs());
	return OrderService::getInstance().pushMessage(request);
}

bool FutureMMStrategy::deleteQuote(Quote& quote_)
{
	if (_request_byEvent_count < 10) {
	    _request_byEvent_count++;
		STRATEGY_ASYNC_LOG_INFO(_logger, "deleteQuote", quote_);
		quote_.quoteStatus = PENDING_DELETE;

        // 复用发单trigger event
		CancelQuoteRequest cancelQuote(quote_.internalId, _eventTriggerTime, _currentTriggerEvent);

	    if (_pBaseInstrument && NULL != _pBaseInstrument->pMarketData)
        {
            cancelQuote.ommBaseInstrumentMdTime = _pBaseInstrument->pMarketData->timeStamp;
            cancelQuote.gatewayBaseInstrumentMdTime = _pBaseInstrument->marketDataRecvOriginTime;
        }
        
        _lastDeletingStrategyLocalId = quote_.strategyLocalId;
		return OrderService::getInstance().pushMessage(cancelQuote);
	}
	else
    {
		if (_request_byEvent_count == 11)
        {
            STRATEGY_ASYNC_LOG_INFO(_logger, "策略内部event流控超限", _request_byEvent_count);
	        _request_byEvent_count++;
        }
		return false;
	}
}

void FutureMMStrategy::onOrder(Order const& order_)
{
	try
	{
		if (order_.strategyId != _strategyId) return;
		int retries = 0;
		while (retries++ < MAX_SEND_RETRIES && !_feedQueue.try_enqueue(order_));
		if (retries >= MAX_SEND_RETRIES)
		{
			STRATEGY_ASYNC_LOG_ERROR(_logger, "将Order推入队列时出现超过最大尝试次数", order_);
		}
	}
	catch (std::exception const& e)
	{
		STRATEGY_ASYNC_LOG_ERROR(_logger, "将Order推入队列时出现异常.异常信息", e.what());
	}
	catch (...)
	{
		STRATEGY_ASYNC_LOG_ERROR(_logger, "将Order推入队列时出现异常.异常信息:无");
	}
}

void FutureMMStrategy::onQuote(const Quote& quote_)
{
	try
	{
		if (quote_.strategyId != _strategyId) return;
		int retries = 0;
		while (retries++ < MAX_SEND_RETRIES && !_feedQueue.try_enqueue(quote_));
		if (retries >= MAX_SEND_RETRIES)
		{
			STRATEGY_ASYNC_LOG_ERROR(_logger, "将Quote推入队列时出现超过最大尝试次数", quote_);
		}
	}
	catch (std::exception const& e)
	{
		STRATEGY_ASYNC_LOG_ERROR(_logger, "将Quote推入队列时出现异常.异常信息", e.what());
	}
	catch (...)
	{
		STRATEGY_ASYNC_LOG_ERROR(_logger, "将Quote推入队列时出现异常.异常信息:无");
	}
}

void FutureMMStrategy::onTrade(const Trade& trade_)
{
	try
	{
		//if (trade_.portfolioId != _portfolioId && !_useTakerMode) return;  //MM策略不接收其他portfolio成交
		LockFreeSPSCQueue<Feed>& tradeFeedQueueName = trade_.portfolioId==_portfolioId ? _feedQueue : _tradeFeedQueueOtherPortfolio;
		//if (strcmp(trade_.instrumentId, _pInstrument->instrumentId) != 0 && strcmp(trade_.instrumentId, _pBaseInstrument->instrumentId) != 0) return;  //只处理MM,Base合约成交
		if (trade_.pInstrument != _pInstrument && trade_.pInstrument != _pBaseInstrument) return; //只处理MM,Base合约成交
		int retries = 0;
		while (retries++ < MAX_SEND_RETRIES && !tradeFeedQueueName.try_enqueue(trade_));
		// while (retries++ < MAX_SEND_RETRIES && !_feedQueue.try_enqueue(trade_));
		if (retries >= MAX_SEND_RETRIES)
		{
			STRATEGY_ASYNC_LOG_ERROR(_logger, "将Trade推入队列时出现超过最大尝试次数. trade" ,trade_);
		}
	}
	catch (std::exception const& e)
	{
		STRATEGY_ASYNC_LOG_ERROR(_logger, "将Trade推入队列时出现异常.异常信息", e.what());
	}
	catch (...)
	{
		STRATEGY_ASYNC_LOG_ERROR(_logger, "将Trade推入队列时出现异常.异常信息:无");
	}
}

void FutureMMStrategy::onTime()
{
	if (!_isLimitInitialized) {
		_isLimitInitialized = initializeLimit();
	}
	if (!_useInvisibleOrder)
	{
		//闪躲开关
		cancelByTimeFlag = false;
		return; }

	auto nowTime = getNowTimeNs();
	int timeOutWithOutMD = _timeOutWithOutMD; //默认270

	if ((nowTime - cardMDTime)/1e+6 > timeOutWithOutMD) //网卡行情没有及时来或者缺失
	{
		if (_pInstrument->exchangeId == ExchangeId::SHFE || _pInstrument->exchangeId == ExchangeId::INE)
		{
			if (estimatedCardTime + 500 * 1e+6 < nowTime)
			{
				estimatedCardTime += 500 * 1e+6;

                STRATEGY_ASYNC_MKV_LOG_START(_logger);
                STRATEGY_ASYNC_MKV_LOG_ADD("estimatedCardTime", estimatedCardTime);
                STRATEGY_ASYNC_MKV_LOG_ADD("cardMDTime", cardMDTime);
                STRATEGY_ASYNC_MKV_LOG_ADD("nowtime", nowTime);
                STRATEGY_ASYNC_MKV_LOG_END("500+");
			}
		}
		else if (estimatedCardTime + 250 * 1e+6 < nowTime) {
			estimatedCardTime += 250 * 1e+6;

            STRATEGY_ASYNC_MKV_LOG_START(_logger);
            STRATEGY_ASYNC_MKV_LOG_ADD("estimatedCardTime", estimatedCardTime);
            STRATEGY_ASYNC_MKV_LOG_ADD("cardMDTime", cardMDTime);
            STRATEGY_ASYNC_MKV_LOG_ADD("nowtime", nowTime);
            STRATEGY_ASYNC_MKV_LOG_END("250+");
		}
	}

	static auto estimatedMakerTime = getNowTimeNs();  //按照250ms一个切片预估的行情时间，初始值为系统当前时间（兼容无行情case）
	int waitTimeWithMD = _waitTimeWithMD; //在预估行情后waitTimeWithMD重新发单,默认40
	int autoCancelTime = _autoCancelTime; //在预估行情后autoCancelTime自动撤单,默认240

	if (estimatedMakerTime < makerMDTime && !_useReferPricing) { //1 来了新的行情，可以报单
		estimatedMakerTime = makerMDTime;
		cancelByTimeFlag = false;
	}
	else if (estimatedMakerTime < referMDTime && _useReferPricing) { //1 来了新的行情，可以报单
		estimatedMakerTime = referMDTime;
		cancelByTimeFlag = false;
	}
	if ((nowTime - estimatedCardTime)/ 1e+6 > waitTimeWithMD &&
		(nowTime - estimatedCardTime)/ 1e+6 < autoCancelTime &&
            cancelByTimeFlag) //2 默认[40,240]范围内可以发单
	{
		cancelByTimeFlag = false;
		cancelByTimeChangeFlag = true;
		estimatedMakerTime = getNowTimeNs();

        STRATEGY_ASYNC_MKV_LOG_START(_logger);
        STRATEGY_ASYNC_MKV_LOG_ADD("cancelByTimeFlag", cancelByTimeFlag);
        STRATEGY_ASYNC_MKV_LOG_ADD("estimatedCardTime", estimatedCardTime);
        STRATEGY_ASYNC_MKV_LOG_ADD("count", nowTime - estimatedCardTime);
        STRATEGY_ASYNC_MKV_LOG_ADD("nowtime", nowTime);
        STRATEGY_ASYNC_MKV_LOG_END("");
	}
    if ((nowTime - estimatedCardTime)/ 1e+6 >= autoCancelTime && !cancelByTimeFlag)//开始撤单
	{   //默认>=240范围不能发单
		cancelByTimeFlag = true;
		cancelByTimeChangeFlag = true;
	    _request_byEvent_count = 0; //一个event允许最多10次报撤单
		cancelByTime = nowTime;

        STRATEGY_ASYNC_MKV_LOG_START(_logger);
        STRATEGY_ASYNC_MKV_LOG_ADD("cancelByTimeFlag", cancelByTimeFlag);
        STRATEGY_ASYNC_MKV_LOG_ADD("estimatedCardTime", estimatedCardTime);
        STRATEGY_ASYNC_MKV_LOG_ADD("count", nowTime - estimatedCardTime);
        STRATEGY_ASYNC_MKV_LOG_ADD("nowtime", nowTime);
        STRATEGY_ASYNC_MKV_LOG_END("");
	}
}

void FutureMMStrategy::processMarketDatas()
{
	while (auto marketData = _marketDataReader.read())
	{
		if (_pInstrument && marketData->pInstrument == _pInstrument)
		{
	        STRATEGY_ASYNC_LOG_WARN(_logger, "maker_in", getNowTimeNs());
			transferMarketData(marketData, maker);
			makerMDTime = maker.datetime;

			if (_pInstrument->exchangeId != ExchangeId::DCE && !_useReferPricing)
			{
				estimatedCardTime = makerMDTime; //网卡行情抖动情况正常，在可接受范围内到达
			}

			STRATEGY_ASYNC_LOG_INFO(_logger, "做市合约行情: ", *marketData, getNowTimeNs());

			if (!_isAvgInitialized)
			{
				_isAvgInitialized = initializeAvg();
			}
			_isMakerChanging = true;

			onFairMaker(); //fair maker

			onEWMA(maker, true); //算EWMA

            getBidQueueRank(lastMaker.tick, maker, _pQuote, _pBidOrder, _pQuoteBidQueueItem, _pQuoteBidQueueCum);
            getAskQueueRank(lastMaker.tick, maker, _pQuote, _pAskOrder, _pQuoteAskQueueItem, _pQuoteAskQueueCum);
			
			lastMaker.tick = maker; //modify 之后不更新lastMaker.tick = maker

			STRATEGY_ASYNC_LOG_INFO(_logger, "maker_out", getNowTimeNs());

			if (_pQuoteBidQueueItem >= 0 && _pQuoteAskQueueItem >= 0)
            {
                STRATEGY_ASYNC_MKV_LOG_START(_logger);
                STRATEGY_ASYNC_MKV_LOG_ADD("_pQuoteBidQueueItem", _pQuoteBidQueueItem);
                STRATEGY_ASYNC_MKV_LOG_ADD("_pQuoteBidQueueCum", _pQuoteBidQueueCum);
                STRATEGY_ASYNC_MKV_LOG_ADD("_pQuoteAskQueueItem", _pQuoteAskQueueItem);
                STRATEGY_ASYNC_MKV_LOG_ADD("_pQuoteAskQueueCum", _pQuoteAskQueueCum);
                STRATEGY_ASYNC_MKV_LOG_END("update Queue");
            }
		}

		if (_pBaseInstrument && (marketData->pInstrument == _pBaseInstrument))
		{
			STRATEGY_ASYNC_LOG_INFO(_logger, "refer_in", getNowTimeNs());

			transferMarketData(marketData, refer);
			referMDTime = refer.datetime;

			if (_pInstrument->exchangeId != ExchangeId::DCE && _useReferPricing)
			{
				estimatedCardTime = referMDTime; //网卡行情抖动情况正常，在可接受范围内到达
			}
			
			STRATEGY_ASYNC_LOG_INFO(_logger, "主力合约行情: ", *marketData, getNowTimeNs());
			
			if (_use_refer_trade_info && _refer_trade_after_firstPack && _pInstrument->exchangeId == ExchangeId::DCE)
			{
				_isReferChanging = false; //规避大商所由于行情20ms延迟，refer_trade之后来
			}
			else
			{
				_isReferChanging = true;
                _fair_refer_on_trade_flag = false; //直到新的refer行情来，并且firstPacket之后没有收到过refer成交，则refer行情有效，否则一直使用探测到的refer trade price。
				onFairRefer(); //定_fair_refer
				onEWMA(refer, false); //算EWMA
			}
			_tradedInTick = false;  //refer pricing 的trade统计以refer行情为准

			STRATEGY_ASYNC_LOG_INFO(_logger, "refer_out", getNowTimeNs());
		}

		// 适用于大商所期货
		// 针对网卡行情有特殊的处理逻辑，对于网卡行情来说marketData->pInstrument是无效的
		// 因为网卡行情对应的合约是不在合约数组中管理的
		// if (_pBaseInstrument && (marketData->instrumentId == "firstpacket")) //dce才有firstpacket
		if (_pBaseInstrument && (strcmp(marketData->instrumentId, "firstpacket") == 0)) //dce才有firstpacket
		{
			STRATEGY_ASYNC_LOG_INFO(_logger, "网卡行情", getNowTimeNs());
			cardMDTime = getNowTimeNs();
			estimatedCardTime = cardMDTime; //网卡行情抖动情况正常，在可接受范围内到达
			_refer_trade_after_firstPack = false;
		}
	}
}

bool FutureMMStrategy::initializeAvg()
{
	if (maker.ask_volume[0] > 0 && maker.bid_volume[0] > 0)
	{
		_avg = (maker.ask_price[0] + maker.bid_price[0]) * 0.5;
		_realPnl = -_net * _avg;
		return true;
	}
	return false;
}

void FutureMMStrategy::processMessage(Trade const& trade)
{
	bool handleManualTrade = _handleManualTrade;
	
	{
        if (trade.pInstrument == _pInstrument)
        {
            if (handleManualTrade && trade.strategyId != _strategyId)
            {
                FutureMM::MMTrade newTrade;
                newTrade.price = trade.tradedPrice;
                newTrade.volume = trade.volumeTraded;
                newTrade.longShort = trade.longShort;
				newTrade.strategyLocalId = trade.strategyLocalId;
				//STRNCPY(newTrade.comments, trade.comments, sizeof(trade.comments));
                newTrade.triggerEvent = trade.triggerEvent;
                onMMTrade(newTrade);
            }
        }

        // 兼容同时是做市合约和主力合约的情况
		// 应该可以使用pInstrument替代
        if (trade.pInstrument == _pBaseInstrument)
        {
            onReferTrade(trade);
        }
	}
}

void FutureMMStrategy::processOtherPortfolioTrades() //通信函数，目前仅收取refer的成交，作为信号
{
	Feed feed;
	while (_tradeFeedQueueOtherPortfolio.try_dequeue(feed))
	{
		if (holds_alternative<Trade>(feed))
        {
            Trade& trade = get<Trade>(feed);
			// if (strcmp(trade.instrumentId, _pBaseInstrument->instrumentId) == 0) {
			if (_pBaseInstrument && trade.pInstrument == _pBaseInstrument)
			{
				onReferTrade(trade);
			}
		}
	}
}

void FutureMMStrategy::processMessage(Order const& order)
{
	int edge = _edge;
	int reverseExceedTicks = _reverseExceedTicks;

	{
		if (strcmp(order.instrumentId, _pInstrument->instrumentId) == 0)
		{
			if (_orderFeedsByInternalOrderId.find(order.strategyLocalId) == _orderFeedsByInternalOrderId.end())
			{
				STRATEGY_ASYNC_LOG_ERROR(_logger, "找不到原订单, order=", order);
				return;
			}
			auto& oldOrder = _orderFeedsByInternalOrderId[order.strategyLocalId];

			auto newTradedVolume = max(order.volumeTraded, oldOrder.volumeTraded) - oldOrder.volumeTraded;
			if (newTradedVolume > 0)
			{
				FutureMM::MMTrade newTrade;
				newTrade.price = order.price;
				newTrade.volume = newTradedVolume;
				newTrade.longShort = order.longShort;
				//STRNCPY(newTrade.comments, order.comments, sizeof(order.comments));
                newTrade.triggerEvent = order.createTriggerEvent;
				newTrade.strategyLocalId = order.strategyLocalId;
				onMMTrade(newTrade);
				_tradedInTick = true;
			}
			oldOrder = order;

			updateObligation();

			bool useReverseOrder = _useReverseOrder;
			bool useReverseOrderTargetPosition = _useReverseOrderTargetPosition;
			int reverseOrderTargetPosition = _reverseOrderTargetPosition;
			if (useReverseOrder && !_reverseOrderModeFlag)
			{
				if (_pBidOrder
					&& order.strategyLocalId == _pBidOrder->strategyLocalId
					&& _pBidOrder->createTriggerEvent == TriggerEvent::MM)
				{
					if (_pBidOrder->orderStatus == OrderStatus::FILLED)
					{
						if (useReverseOrderTargetPosition)
						{
							if (_net > reverseOrderTargetPosition)
							{
								_reverseOrderModeFlag = true;
								_reverseLastPeriodsCount = 0;
								_reverseSide = SHORT_;
								_bidP = _revBidP = _pBidOrder->price - edge * _tick - reverseExceedTicks * _tick;
								_askP = _revAskP = _pBidOrder->price - reverseExceedTicks * _tick;
								_revBidV = _lots;
								_revAskV = min(2 * _lots, _net - reverseOrderTargetPosition);
								
                                STRATEGY_ASYNC_MKV_LOG_START(_logger);
                                STRATEGY_ASYNC_MKV_LOG_ADD("useReverseOrderTargetPosition", useReverseOrderTargetPosition);
                                STRATEGY_ASYNC_MKV_LOG_ADD("reverseOrderTargetPosition=", reverseOrderTargetPosition);
                                STRATEGY_ASYNC_MKV_LOG_ADD("net", _net);
                                STRATEGY_ASYNC_MKV_LOG_ADD("_reverseSide", _reverseSide);
                                STRATEGY_ASYNC_MKV_LOG_ADD("_bidP", _bidP);
                                STRATEGY_ASYNC_MKV_LOG_ADD("_askP", _askP);
                                STRATEGY_ASYNC_MKV_LOG_ADD("_revBidV", _revBidV);
                                STRATEGY_ASYNC_MKV_LOG_ADD("_revAskV", _revAskV);
                                STRATEGY_ASYNC_MKV_LOG_END("反手单触发");
							}
						}
						else
						{
							_reverseOrderModeFlag = true;
							_reverseLastPeriodsCount = 0;
							_reverseSide = SHORT_;
							_bidP = _revBidP = _pBidOrder->price - edge * _tick - reverseExceedTicks * _tick;
							_askP = _revAskP = _pBidOrder->price - reverseExceedTicks * _tick;
							_revBidV = _lots;
							_revAskV = 2 * _lots;
							
                            STRATEGY_ASYNC_MKV_LOG_START(_logger);
                            STRATEGY_ASYNC_MKV_LOG_ADD("useReverseOrderTargetPosition", useReverseOrderTargetPosition);
                            STRATEGY_ASYNC_MKV_LOG_ADD("reverseOrderTargetPosition=", reverseOrderTargetPosition);
                            STRATEGY_ASYNC_MKV_LOG_ADD("net", _net);
                            STRATEGY_ASYNC_MKV_LOG_ADD("_reverseSide", _reverseSide);
                            STRATEGY_ASYNC_MKV_LOG_ADD("_bidP", _bidP);
                            STRATEGY_ASYNC_MKV_LOG_ADD("_askP", _askP);
                            STRATEGY_ASYNC_MKV_LOG_ADD("_revBidV", _revBidV);
                            STRATEGY_ASYNC_MKV_LOG_ADD("_revAskV", _revAskV);
                            STRATEGY_ASYNC_MKV_LOG_END("反手单触发");
						}
					}
				}
				else if (_pAskOrder
					&& order.strategyLocalId == _pAskOrder->strategyLocalId
					&& _pAskOrder->createTriggerEvent == TriggerEvent::MM)
				{
					if (_pAskOrder->orderStatus == OrderStatus::FILLED)
					{
						if (useReverseOrderTargetPosition)
						{
							if (_net < reverseOrderTargetPosition)
							{
								_reverseOrderModeFlag = true;
								_reverseLastPeriodsCount = 0;
								_reverseSide = LONG_;
								_bidP = _revBidP = _pAskOrder->price + reverseExceedTicks * _tick;
								_askP = _revAskP = _pAskOrder->price + edge * _tick + reverseExceedTicks * _tick;
								_revBidV = min(2 * _lots, reverseOrderTargetPosition - _net);
								_revAskV = _lots;
								
                                STRATEGY_ASYNC_MKV_LOG_START(_logger);
                                STRATEGY_ASYNC_MKV_LOG_ADD("useReverseOrderTargetPosition", useReverseOrderTargetPosition);
                                STRATEGY_ASYNC_MKV_LOG_ADD("reverseOrderTargetPosition=", reverseOrderTargetPosition);
                                STRATEGY_ASYNC_MKV_LOG_ADD("net", _net);
                                STRATEGY_ASYNC_MKV_LOG_ADD("_reverseSide", _reverseSide);
                                STRATEGY_ASYNC_MKV_LOG_ADD("_bidP", _bidP);
                                STRATEGY_ASYNC_MKV_LOG_ADD("_askP", _askP);
                                STRATEGY_ASYNC_MKV_LOG_ADD("_revBidV", _revBidV);
                                STRATEGY_ASYNC_MKV_LOG_ADD("_revAskV", _revAskV);
                                STRATEGY_ASYNC_MKV_LOG_END("反手单触发");
							}
						}
						else
						{
							_reverseOrderModeFlag = true;
							_reverseLastPeriodsCount = 0;
							_reverseSide = LONG_;
							_bidP = _revBidP = _pAskOrder->price + reverseExceedTicks * _tick;
							_askP = _revAskP = _pAskOrder->price + edge * _tick + reverseExceedTicks * _tick;
							_revBidV = 2 * _lots;
							_revAskV = _lots;
							
                            STRATEGY_ASYNC_MKV_LOG_START(_logger);
                            STRATEGY_ASYNC_MKV_LOG_ADD("useReverseOrderTargetPosition", useReverseOrderTargetPosition);
                            STRATEGY_ASYNC_MKV_LOG_ADD("reverseOrderTargetPosition=", reverseOrderTargetPosition);
                            STRATEGY_ASYNC_MKV_LOG_ADD("net", _net);
                            STRATEGY_ASYNC_MKV_LOG_ADD("_reverseSide", _reverseSide);
                            STRATEGY_ASYNC_MKV_LOG_ADD("_bidP", _bidP);
                            STRATEGY_ASYNC_MKV_LOG_ADD("_askP", _askP);
                            STRATEGY_ASYNC_MKV_LOG_ADD("_revBidV", _revBidV);
                            STRATEGY_ASYNC_MKV_LOG_ADD("_revAskV", _revAskV);
                            STRATEGY_ASYNC_MKV_LOG_END("反手单触发");
						}
					}
				}
			}
		}
	}
}

void FutureMMStrategy::processMessage(Quote const& quote)
{
	int edge = _edge;
	int reverseExceedTicks = _reverseExceedTicks;

	{
		if (strcmp(quote.instrumentId, _pInstrument->instrumentId) == 0)
		{
			if (_quoteFeedsByInternalQuoteId.find(quote.strategyLocalId) == _quoteFeedsByInternalQuoteId.end())
			{
				STRATEGY_ASYNC_LOG_ERROR(_logger, "找不到原订单, quote=", quote);
				return;
			}
			auto& oldQuote = _quoteFeedsByInternalQuoteId[quote.strategyLocalId];

			auto newBidTradedVolume = max(quote.bidSide.volumeTraded, oldQuote.bidSide.volumeTraded) - oldQuote.bidSide.volumeTraded;
			if (newBidTradedVolume > 0)
			{
				FutureMM::MMTrade newTrade;
				newTrade.price = quote.bidSide.price;
				newTrade.volume = newBidTradedVolume;
				newTrade.longShort = LongShort::LONG_;
				//STRNCPY(newTrade.comments, quote.comments, sizeof(quote.comments));
                newTrade.triggerEvent = quote.createTriggerEvent;
				newTrade.strategyLocalId = quote.strategyLocalId;
				onMMTrade(newTrade);
				_tradedInTick = true;
			}
			
			auto newAskTradedVolume = max(quote.askSide.volumeTraded, oldQuote.askSide.volumeTraded) - oldQuote.askSide.volumeTraded;
			if (newAskTradedVolume > 0)
			{
				FutureMM::MMTrade newTrade;
				newTrade.price = quote.askSide.price;
				newTrade.volume = newAskTradedVolume;
                newTrade.longShort = LongShort::SHORT_;
				//STRNCPY(newTrade.comments, quote.comments, sizeof(quote.comments));
                newTrade.triggerEvent = quote.createTriggerEvent;
				newTrade.strategyLocalId = quote.strategyLocalId;
				onMMTrade(newTrade);
				_tradedInTick = true;
			}
			
			oldQuote = quote;
			if (_pPreQuote && _pPreQuote->strategyLocalId == quote.strategyLocalId)
			{
				if (getSimpleOrderStatus(_pPreQuote) == SimpleOrderStatus::Terminated)
				{
					_pPreQuote = nullptr;
				}
			}

			updateObligation();

			bool useReverseOrder = _useReverseOrder;
			bool useReverseOrderTargetPosition = _useReverseOrderTargetPosition;
			int reverseOrderTargetPosition = _reverseOrderTargetPosition;
			if (useReverseOrder && !_reverseOrderModeFlag)
			{
				if (quote.bidSide.orderStatus == OrderStatus::FILLED
					&& (quote.createTriggerEvent == TriggerEvent::MM
						|| quote.createTriggerEvent == TriggerEvent::AskReverse))
				{
					if (useReverseOrderTargetPosition)
					{
						if (_net > reverseOrderTargetPosition)
						{
							_reverseOrderModeFlag = true;
							_reverseLastPeriodsCount = 0;
							_reverseSide = SHORT_;
							_bidP = _revBidP = quote.bidSide.price - edge * _tick - reverseExceedTicks * _tick;
							_askP = _revAskP = quote.bidSide.price - reverseExceedTicks * _tick;
							if (_pInstrument->exchangeId == ExchangeId::DCE)
							{
								_revBidV = _lots;
								_revAskV = min(2 * _lots, _net - reverseOrderTargetPosition);
							}
							else
							{
								_revBidV = min(2 * _lots, _net - reverseOrderTargetPosition);
								_revAskV = min(2 * _lots, _net - reverseOrderTargetPosition);
							}
                            STRATEGY_ASYNC_MKV_LOG_START(_logger);
                            STRATEGY_ASYNC_MKV_LOG_ADD("useReverseOrderTargetPosition", useReverseOrderTargetPosition);
                            STRATEGY_ASYNC_MKV_LOG_ADD("reverseOrderTargetPosition=", reverseOrderTargetPosition);
                            STRATEGY_ASYNC_MKV_LOG_ADD("net", _net);
                            STRATEGY_ASYNC_MKV_LOG_ADD("_reverseSide", _reverseSide);
                            STRATEGY_ASYNC_MKV_LOG_ADD("_bidP", _bidP);
                            STRATEGY_ASYNC_MKV_LOG_ADD("_askP", _askP);
                            STRATEGY_ASYNC_MKV_LOG_ADD("_revBidV", _revBidV);
                            STRATEGY_ASYNC_MKV_LOG_ADD("_revAskV", _revAskV);
                            STRATEGY_ASYNC_MKV_LOG_END("反手单触发");
						}
					}
					else
					{
						_reverseOrderModeFlag = true;
						_reverseLastPeriodsCount = 0;
						_reverseSide = SHORT_;
						_bidP = _revBidP = quote.bidSide.price - edge * _tick - reverseExceedTicks * _tick;
						_askP = _revAskP = quote.bidSide.price - reverseExceedTicks * _tick;
						if (_pInstrument->exchangeId == ExchangeId::DCE)
						{
							_revBidV = _lots;
							_revAskV = 2 * _lots;
						}
						else
						{
							_revBidV = 2 * _lots;
							_revAskV = 2 * _lots;
						}
                        STRATEGY_ASYNC_MKV_LOG_START(_logger);
                        STRATEGY_ASYNC_MKV_LOG_ADD("useReverseOrderTargetPosition", useReverseOrderTargetPosition);
                        STRATEGY_ASYNC_MKV_LOG_ADD("reverseOrderTargetPosition=", reverseOrderTargetPosition);
                        STRATEGY_ASYNC_MKV_LOG_ADD("net", _net);
                        STRATEGY_ASYNC_MKV_LOG_ADD("_reverseSide", _reverseSide);
                        STRATEGY_ASYNC_MKV_LOG_ADD("_bidP", _bidP);
                        STRATEGY_ASYNC_MKV_LOG_ADD("_askP", _askP);
                        STRATEGY_ASYNC_MKV_LOG_ADD("_revBidV", _revBidV);
                        STRATEGY_ASYNC_MKV_LOG_ADD("_revAskV", _revAskV);
                        STRATEGY_ASYNC_MKV_LOG_END("反手单触发");
					}
				}
				else if (quote.askSide.orderStatus == OrderStatus::FILLED
					&& (quote.createTriggerEvent == TriggerEvent::MM
						|| quote.createTriggerEvent == TriggerEvent::BidReverse))
				{
					if (useReverseOrderTargetPosition)
					{
						if (_net < reverseOrderTargetPosition)
						{
							_reverseOrderModeFlag = true;
							_reverseLastPeriodsCount = 0;
							_reverseSide = LONG_;
							_bidP = _revBidP = quote.askSide.price + reverseExceedTicks * _tick;
							_askP = _revAskP = quote.askSide.price + edge * _tick + reverseExceedTicks * _tick;
							if (_pInstrument->exchangeId == ExchangeId::DCE)
							{
								_revBidV = min(2 * _lots, reverseOrderTargetPosition - _net);
								_revAskV = _lots;
							}
							else
							{
								_revBidV = min(2 * _lots, reverseOrderTargetPosition - _net);
								_revAskV = min(2 * _lots, reverseOrderTargetPosition - _net);
							}
                            STRATEGY_ASYNC_MKV_LOG_START(_logger);
                            STRATEGY_ASYNC_MKV_LOG_ADD("useReverseOrderTargetPosition", useReverseOrderTargetPosition);
                            STRATEGY_ASYNC_MKV_LOG_ADD("reverseOrderTargetPosition=", reverseOrderTargetPosition);
                            STRATEGY_ASYNC_MKV_LOG_ADD("net", _net);
                            STRATEGY_ASYNC_MKV_LOG_ADD("_reverseSide", _reverseSide);
                            STRATEGY_ASYNC_MKV_LOG_ADD("_bidP", _bidP);
                            STRATEGY_ASYNC_MKV_LOG_ADD("_askP", _askP);
                            STRATEGY_ASYNC_MKV_LOG_ADD("_revBidV", _revBidV);
                            STRATEGY_ASYNC_MKV_LOG_ADD("_revAskV", _revAskV);
                            STRATEGY_ASYNC_MKV_LOG_END("反手单触发");
						}
					}
					else
					{
						_reverseOrderModeFlag = true;
						_reverseLastPeriodsCount = 0;
						_reverseSide = LONG_;
						_bidP = _revBidP = quote.askSide.price + reverseExceedTicks * _tick;
						_askP = _revAskP = quote.askSide.price + edge * _tick + reverseExceedTicks * _tick;
						if (_pInstrument->exchangeId == ExchangeId::DCE)
						{
							_revBidV = 2 * _lots;
							_revAskV = _lots;
						}
						else
						{
							_revBidV = 2 * _lots;
							_revAskV = 2 * _lots;
						}
                        STRATEGY_ASYNC_MKV_LOG_START(_logger);
                        STRATEGY_ASYNC_MKV_LOG_ADD("useReverseOrderTargetPosition", useReverseOrderTargetPosition);
                        STRATEGY_ASYNC_MKV_LOG_ADD("reverseOrderTargetPosition=", reverseOrderTargetPosition);
                        STRATEGY_ASYNC_MKV_LOG_ADD("net", _net);
                        STRATEGY_ASYNC_MKV_LOG_ADD("_reverseSide", _reverseSide);
                        STRATEGY_ASYNC_MKV_LOG_ADD("_bidP", _bidP);
                        STRATEGY_ASYNC_MKV_LOG_ADD("_askP", _askP);
                        STRATEGY_ASYNC_MKV_LOG_ADD("_revBidV", _revBidV);
                        STRATEGY_ASYNC_MKV_LOG_ADD("_revAskV", _revAskV);
                        STRATEGY_ASYNC_MKV_LOG_END("反手单触发");
					}
				}
			}
		}
	}
}

bool FutureMMStrategy::checkNearMarketClose()
{
	auto exchangeTime = TradingTimeManager::getInstance().getExchangeTime(_pInstrument->exchangeId);
	auto exchangeTimet = system_clock::to_time_t(exchangeTime);
	auto local_time = *localtime(&exchangeTimet);
	auto hour = local_time.tm_hour;
	auto minute = local_time.tm_min;
	STRATEGY_LOG_DEBUG(_logger, "checkNearMarketClose: hour=" << hour << ", minute=" << minute);
	if (hour == 14 && minute >= 55)
	{
		return true;
	}
	else if (hour == 22 && minute >= 55)
	{
		return true;
	}
	else
	{
		return false;
	}
}

void FutureMMStrategy::updateAutoCloseMode()
{
	bool useAutoCloseFlag = _useAutoCloseFlag;

	if (useAutoCloseFlag && checkNearMarketClose())
	{
		_isAutoCloseMode = true;
	}
	else
	{
		_isAutoCloseMode = false;
	}
}

void FutureMMStrategy::makerFilter()
{
	double loss = _loss;
	VolumeType maxPos = _maxPos;

	if (_pBaseInstrument != nullptr)
	{
		if (_isQuoting)
		{
			if (abs(_net) >= 1.5 * maxPos)
			{
				_isQuoting = false;
				_pauseCount = _rCount + 1;
				STRATEGY_ASYNC_LOG_WARN(_logger, "Net Position limit pause");
				return;
			}

			if ((maker.bid_volume[0] > 0 &&  maker.bid_price[0] > _makerUpperLimit - 5 * _tick)
					|| (maker.ask_volume[0] > 0 && maker.ask_price[0] < _makerLowerLimit + 5 * _tick))
			{
				_isQuoting = false;
				_pauseCount = _rCount + 100;
				STRATEGY_ASYNC_LOG_WARN(_logger, "price limit pause");
				return;
			}

			if (_cumPnl < -_maxLoss)
			{
				_isQuoting = false;
				_pauseCount = _rCount + 10;
				_maxLoss += loss;
				STRATEGY_ASYNC_LOG_WARN(_logger, "maker Loss limit pause");
				return;
			}

			if (_mBid.getCount() > 5
				&& (maker.ask_price[0] < lastMaker.tick.bid_price[0] - _tick
					|| maker.bid_price[0] > lastMaker.tick.ask_price[0] + _tick))
			{
				_isQuoting = false;
				_pauseCount = _rCount + 1;
				STRATEGY_ASYNC_LOG_WARN(_logger, "maker gap limit pause");
				return;
			}
		}
	}
}

void FutureMMStrategy::refreshPrice()
{
	double loss = _loss;
	int edge = _edge;
	VolumeType maxPos = _maxPos;
	VolumeType validVolume = _validVolume;
	VolumeType safeVolume = _safeVolume;
	double gamma = _gamma;
	double eta = _eta;
	bool isBetter = _isBetter;
	int minEdge = _minEdge;
	bool useReverseOrder = _useReverseOrder;

	_request_byEvent_count = 0; //follow market定价，一个event允许最多10次报撤单

	_lots = _pInstrument->lots[_level];
	if (maker.ask_volume[0] > 0 && maker.bid_volume[0] > 0)
	{
		_spread = maker.ask_price[0] - maker.bid_price[0];
	}
	else
	{
		_spread = 3 * edge * _tick;
	}
	_spread /= _tick;
	double away_price = _tick * max(1., _adjust * eta * max(max((double)edge / 3, _spread / 2), 3 * _stdRange));
	auto ask = getAsk5(maker, _adjust * eta * validVolume, away_price);
	auto bid = getBid5(maker, _adjust * eta * validVolume, away_price);
	auto askSafe = getAsk5(maker, safeVolume, away_price);
	auto bidSafe = getBid5(maker, safeVolume, away_price);
	_fair = getFairPrice(_fair, ask.price, bid.price, edge * _tick);

	//refer pricing 只需更新到_fair，不继续follow market 定价
	if (_useReferPricing)
	{
		return;
	}
	
	if (_net != 0 && _fair)
	{
		_pnl = _net * (_fair - _avg) / (abs(_net) * _tick);
	}
	else
	{
		_pnl = 0.;
	}
	auto fade = getFadeVolume(_net, gamma);
	if (useReverseOrder)
	{
		ask = getAsk5(maker, eta * validVolume + fade.bidFade, away_price);
		bid = getBid5(maker, eta * validVolume + fade.askFade, away_price);
		if (_net < lastMaker.net && lastMaker.net < -1)
		{
			bid.price -= 2 * away_price;
		}
		if (_net > lastMaker.net && lastMaker.net > 1)
		{
			ask.price += 2 * away_price;
		}
	}
	else
	{
		ask = getAsk5(maker, eta * validVolume + fade.askFade, away_price);
		bid = getBid5(maker, eta * validVolume + fade.bidFade, away_price);
		if (_net < lastMaker.net && lastMaker.net < -1)
		{
			ask.price += 2 * away_price;
		}
		if (_net > lastMaker.net && lastMaker.net > 1)
		{
			bid.price -= 2 * away_price;
		}
	}
	if (_useSVMSignal)
	{
		ask.price += _SVMSignal * _tick;
		bid.price += _SVMSignal * _tick;
	}
	if (_isAutoCloseMode)
	{
		ask.price = max(ask.price, maker.ask_price[0] + _tick);
		bid.price = min(bid.price, maker.bid_price[0] - _tick);
	}
	if (_mBid.getCount() > 10)
	{
		STRATEGY_LOG_DEBUG(_logger, "refreshPrice:"
			<< _mBid.getCount()
			<< ",askP:" << ask.price
			<< ",bidLastMax:" << _mBid.getLastMax(5)
			<< ",askLast-tick:" << _mAsk.getLast() - _tick
			<< ",askSafe-tick:" << askSafe.price - _tick
			<< ",bidP:" << bid.price
			<< ",askLastMin:" << _mAsk.getLastMin(5)
			<< ",bidLast+tick:" << _mBid.getLast() + _tick
			<< ",bidSafe+tick:" << bidSafe.price + _tick);

		ask.price = max(ask.price, _mBid.getLastMax(5));
		ask.price = max(ask.price, _mAsk.getLast() - _tick);
		ask.price = max(ask.price, askSafe.price - _tick);

		bid.price = min(bid.price, _mAsk.getLastMin(5));
		bid.price = min(bid.price, _mBid.getLast() + _tick);
		bid.price = min(bid.price, bidSafe.price + _tick);

		_stdRange = _mFair.getLastStd(7) / _tick;
	}
	ask.price = min(ask.price, maker.ask_price[0] + edge * _tick);
	bid.price = max(bid.price, maker.bid_price[0] - edge * _tick);
	if (isBetter
		&& _mBid.getCount() > 150
		&& (!_pBaseInstrument || _rCount > 30 + _pauseCount)
		&& _cumPnl > -2 * loss
		&& abs(_net) < 0.6 * maxPos)
	{
		//_adjust = 0.5; //实盘没用的选项，TODO删除
		_adjust = 1;
	}
	else
	{
		_adjust = 1;
	}
	
	_bidP = _tick * round(bid.price / _tick);
	_askP = _tick * round(ask.price / _tick);
	if (minEdge > 1)
	{
		if (PriceType gg = (_tick * minEdge - (_askP - _bidP)); gg > 0)
		{
			PriceType smallerSide = floor(gg / 2 / _tick) * _tick;
			PriceType biggerSide = gg - smallerSide;
			if (_useReverseOrder)
			{
				if (_net >= 0)
				{
					_askP += biggerSide;
					_bidP -= smallerSide;
				}
				else
				{
					_askP += smallerSide;
					_bidP -= biggerSide;
				}
			}
			else
			{
				if (_net >= 0)
				{
					_askP += smallerSide;
					_bidP -= biggerSide;
				}
				else
				{
					_askP += biggerSide;
					_bidP -= smallerSide;
				}
			}
		}
	}
	_stdEdge = round((_askP - _bidP) / _tick);
	if (_reverseOrderModeFlag)
	{
		_bidP = _revBidP;
		_askP = _revAskP;
	}
	if (_askP > 0 && _bidP > 0)
	{
		_mAsk.insert(_askP);
		_mBid.insert(_bidP);
		_mFair.insert(_fair);
	}

	_cumPnl = round((_net * _fair + _realPnl) * _mu);

    STRATEGY_ASYNC_MKV_LOG_START(_logger);
    STRATEGY_ASYNC_MKV_LOG_ADD("mbidcount", _mBid.getCount());
    STRATEGY_ASYNC_MKV_LOG_ADD("myBid", _bidP);
    STRATEGY_ASYNC_MKV_LOG_ADD("myAsk", _askP);
    STRATEGY_ASYNC_MKV_LOG_ADD("bestBid", maker.bid_price[0]);
    STRATEGY_ASYNC_MKV_LOG_ADD("bestAsk", maker.ask_price[0]);
    STRATEGY_ASYNC_MKV_LOG_ADD("edge", _stdEdge);
    STRATEGY_ASYNC_MKV_LOG_ADD("pnl", _pnl);
    STRATEGY_ASYNC_MKV_LOG_ADD("net", _net);
    STRATEGY_ASYNC_MKV_LOG_ADD("cumPnl", _cumPnl);
    STRATEGY_ASYNC_MKV_LOG_ADD("stdRange", _stdRange);
    STRATEGY_ASYNC_MKV_LOG_ADD("lots", _lots);
    STRATEGY_ASYNC_MKV_LOG_ADD("spread", _spread);
    STRATEGY_ASYNC_MKV_LOG_ADD("fair", _fair);
    STRATEGY_ASYNC_MKV_LOG_ADD("reverseOrderModeFlag", _reverseOrderModeFlag);
    STRATEGY_ASYNC_MKV_LOG_END("refreshPrice");
}

bool FutureMMStrategy::checkHedge()
{
	double edge = _edge;
	double stopFactor = _stopFactor;
	int autoCloseSpreadTicks = _autoCloseSpreadTicks;

	if (_net != 0 && _isAutoCloseMode)
	{
		if (maker.ask_price[0] - maker.bid_price[0] <= autoCloseSpreadTicks * _tick)
		{
			STRATEGY_ASYNC_LOG_INFO(_logger, "AutoClose Triggered");
			return true;
		}
	}
    
    if (abs(_net)>=1.5*_maxPos  && _useAutoHedge && _maxPos>2*_lots) //防止交易员不小心maxPos填写成0，不然会无限AutoHedge
    {
        if (maker.ask_price[0] - maker.bid_price[0] <= max(_edge * _tick, _tick))
        {
			STRATEGY_ASYNC_LOG_WARN(_logger, "AutoHedge Triggered");
            return true;
        }
    }

	if (_reverseOrderList.size()>0)
	{
		STRATEGY_ASYNC_LOG_WARN(_logger, "Reverse Triggered");
		return true;
	}

	_stop = stopFactor * max((double)edge, _stdRange) * ((double)_lots / (abs(_net) + _lots));
	_stop = max(_stop, (double)edge);
	bool ret = _net != 0
		&& _spread > 0
		&& _spread <= max(1., 0.8 * edge)
		&& _stdRange < 1.
		&& _stdEdge < 1.2 * edge
		&& abs(_pnl) >= _stop;
	if (!_useReferPricing) { ret = ret && _mBid.getCount() > 5; }

    STRATEGY_ASYNC_MKV_LOG_START(_logger);
    STRATEGY_ASYNC_MKV_LOG_ADD("ret", ret);
    STRATEGY_ASYNC_MKV_LOG_ADD("mBidCount", _mBid.getCount());
    STRATEGY_ASYNC_MKV_LOG_ADD("stop", _stop);
    STRATEGY_ASYNC_MKV_LOG_ADD("net", _net);
    STRATEGY_ASYNC_MKV_LOG_ADD("spread", _spread);
    STRATEGY_ASYNC_MKV_LOG_ADD("edge", edge);
    STRATEGY_ASYNC_MKV_LOG_ADD("stdRange", _stdRange);
    STRATEGY_ASYNC_MKV_LOG_ADD("PNL", _pnl);
    STRATEGY_ASYNC_MKV_LOG_END("checkHedge");

	return ret;
}

bool FutureMMStrategy::doSendHedge()
{
	VolumeType maxV = _maxV;
	Order hedgeOrder;
	if (_reverseOrderList.size()>0) { //优先对冲反手队列
        for (vector<Order>::iterator it = _reverseOrderList.begin(); it != _reverseOrderList.end();) { //出队列，决定价格,量
            if (hedgeOrder.longShort == LONG_SHORT_UNINITIALIZED) { //未初始化
                hedgeOrder.longShort = it->longShort;
                hedgeOrder.price = it->price;
                hedgeOrder.volumeOriginalTotal = it->volumeOriginalTotal;
				strcpy(hedgeOrder.comments, it->comments);
                hedgeOrder.createTriggerEvent = it->createTriggerEvent;
                _reverseOrderList.erase(it);
            }
            else if (hedgeOrder.createTriggerEvent == it->createTriggerEvent && hedgeOrder.longShort == it->longShort && hedgeOrder.price == it->price) {
                hedgeOrder.volumeOriginalTotal += it->volumeOriginalTotal;
                _reverseOrderList.erase(it);
            }
            else{
                break;
            }
        }
	}
	else if (_isAutoCloseMode)
	{
		hedgeOrder.volumeOriginalTotal = min(maxV, abs(_net));
		strcpy(hedgeOrder.comments, "Hedge");
        hedgeOrder.createTriggerEvent = TriggerEvent::Hedge;
        
        if (_net > 0)
        {
            hedgeOrder.longShort = SHORT_;
            hedgeOrder.price = maker.bid_price[0];
        }
        else if (_net < 0)
        {
            hedgeOrder.longShort = LONG_;
            hedgeOrder.price = maker.ask_price[0];
        }
        else
        {
            return false;
        }
	}
    else if (abs(_net)>=1.5*_maxPos  && _useAutoHedge && _maxPos>2*_lots){
        hedgeOrder.volumeOriginalTotal = _lots;
		strcpy(hedgeOrder.comments, "Hedge");
        hedgeOrder.createTriggerEvent = TriggerEvent::Hedge;
        if (_net > 0)
        {
            hedgeOrder.longShort = SHORT_;
            hedgeOrder.price = maker.bid_price[0];
        }
        else
        {
            hedgeOrder.longShort = LONG_;
            hedgeOrder.price = maker.ask_price[0];
        }
    }
    else
	{
		VolumeType VV = min(maxV, max(1, int(round(abs(_net / 1.3)))));
		hedgeOrder.volumeOriginalTotal = VV;
		strcpy(hedgeOrder.comments, "Hedge");
        hedgeOrder.createTriggerEvent = TriggerEvent::Hedge;
        if (_net > 0)
        {
            hedgeOrder.longShort = SHORT_;
            hedgeOrder.price = maker.bid_price[0];
        }
        else
        {
            hedgeOrder.longShort = LONG_;
            hedgeOrder.price = maker.ask_price[0];
        }
	}

	STRNCPY(hedgeOrder.instrumentId, _pInstrument->instrumentId, sizeof(hedgeOrder.instrumentId));
    hedgeOrder.pInstrument = _pInstrument;
	hedgeOrder.openClose = getOpenClose(_pInstrument, hedgeOrder.longShort, hedgeOrder.volumeOriginalTotal);
	
	hedgeOrder.orderType = LIMIT;
	hedgeOrder.matchCondition = FAK;
	hedgeOrder.exchangeId = _pInstrument->exchangeId;

	if (hedgeOrder.volumeOriginalTotal <= 0)
	{
		return false;
	}
	if (isnan(hedgeOrder.price)
		|| hedgeOrder.price < _pInstrument->lowerLimit || hedgeOrder.price > _pInstrument->upperLimit)
	{
		return false;
	}
    if (hedgeOrder.longShort == SHORT_ && _net-hedgeOrder.volumeOriginalTotal<-1.5*_maxPos-_lots){ //允许范围 【-1.5maxPos-lots, 1.5maxPos+lots】,超出范围风控risk限制
        return false;
    }
    else if (hedgeOrder.longShort == LONG_ && _net+hedgeOrder.volumeOriginalTotal>1.5*_maxPos+_lots){
        return false;
    }
	if (_pHedgeOrder = sendOrderWithoutInternalOrderId(hedgeOrder, _level, false); _pHedgeOrder)
	{
        STRATEGY_ASYNC_MKV_LOG_START(_logger);
        STRATEGY_ASYNC_MKV_LOG_ADD("net", _net);
        STRATEGY_ASYNC_MKV_LOG_ADD("pnl", _pnl);
        STRATEGY_ASYNC_MKV_LOG_ADD("internalid", _pHedgeOrder->internalId);
        STRATEGY_ASYNC_MKV_LOG_ADD("sLocalId", _pHedgeOrder->strategyLocalId);
        STRATEGY_ASYNC_MKV_LOG_END("send hedgeOrder");
		return true;
	}
	return false;
}

bool FutureMMStrategy::doCancelAll()
{
	return _useQuote ? doCancelAllQuote() : doCancelAllOrder();
}

// 这里可以加入超时处理逻辑
bool FutureMMStrategy::doCancelAllQuote()
{
	switch (auto preQuoteStatus = getSimpleOrderStatus(_pPreQuote); preQuoteStatus)
	{
	case SimpleOrderStatus::PendingAdd:
		if (_pInstrument->platformId == PlatformId::ESUNNY || _pInstrument->platformId == PlatformId::YD || _pInstrument->exchangeId == ExchangeId::GFEX)
        {
            break;
        }//ZCE 易盛柜台，不做处理
		else if (_pPreQuote->internalId != UNINITIALIZED_INT)
        {
			deleteQuote(*_pPreQuote);
			break;
		}
		break;
	case SimpleOrderStatus::ExchangeOrder:
		deleteQuote(*_pPreQuote);
		break;
	case SimpleOrderStatus::Terminated:
		_pPreQuote = nullptr;
		break;
	default:
		break;
	}

	switch (auto quoteStatus = getSimpleOrderStatus(_pQuote); quoteStatus)
	{
	case SimpleOrderStatus::PendingAdd:
		if (_pInstrument->platformId == PlatformId::ESUNNY || _pInstrument->platformId == PlatformId::YD || _pInstrument->exchangeId == ExchangeId::GFEX)
        {
            break;
        }//ZCE 易盛柜台，不做处理
		else if (_pQuote->internalId != UNINITIALIZED_INT)
        {
			deleteQuote(*_pQuote);
			break;
		}
        break;
	case SimpleOrderStatus::ExchangeOrder:
		deleteQuote(*_pQuote);
		break;
	case SimpleOrderStatus::Terminated:
		_pQuote = _pPreQuote;
		break;
	default:
		break;
	}

	return !_pPreQuote && !_pQuote;
}

bool FutureMMStrategy::doCancelAllOrder()
{
	switch (auto bidOrderStatus = getSimpleOrderStatus(_pBidOrder); bidOrderStatus)
	{
	case SimpleOrderStatus::ExchangeOrder:
		if (_request_byEvent_count < 10)
        {
		    _request_byEvent_count++;
			deleteOrder(*_pBidOrder);
			_lastDeletingStrategyLocalBidId = _pBidOrder->strategyLocalId;
		}
		else
        {
			if (_request_byEvent_count == 11)
            {
		        _request_byEvent_count++;
                STRATEGY_ASYNC_LOG_WARN(_logger, "策略内部event流控超限", _request_byEvent_count);
            }
			return false;
		}
		break;
	case SimpleOrderStatus::Terminated:
		_pBidOrder = nullptr;
		break;
	default:
		break;
	}

	switch (auto askOrderStatus = getSimpleOrderStatus(_pAskOrder); askOrderStatus)
	{
	case SimpleOrderStatus::ExchangeOrder:
		if (_request_byEvent_count < 10)
        {
		    _request_byEvent_count++;
			deleteOrder(*_pAskOrder);
			_lastDeletingStrategyLocalAskId = _pAskOrder->strategyLocalId;
		}
		else
        {
			if (_request_byEvent_count == 11)
            {
		        _request_byEvent_count++;
                STRATEGY_ASYNC_LOG_WARN(_logger, "策略内部event流控超限", _request_byEvent_count);
            }
			return false;
		}
		break;
	case SimpleOrderStatus::Terminated:
		_pAskOrder = nullptr;
		break;
	default:
		break;
	}

	return !_pBidOrder && !_pAskOrder;
}

bool FutureMMStrategy::doSend()
{
	if (_request_byEvent_count < 10)
    {
	    _request_byEvent_count++;
		return _useQuote ? doSendQuote() : doSendOrder();
	}
	else
    {
		if (_request_byEvent_count == 11)
        {
	        _request_byEvent_count++;
            STRATEGY_ASYNC_LOG_WARN(_logger, "策略内部event流控超限", _request_byEvent_count);
        }
		return false;
	}
		
}

bool FutureMMStrategy::doSendQuote()
{
	int maxV = _maxV;

	if (_pQuote) return false;

	int64_t internalQuoteId = orderIdGenerator++;

	Quote& quote = _quoteFeedsByInternalQuoteId[internalQuoteId];
	quote.quoteStatus = PENDING_ADD;
	quote.bidSide.orderStatus = PENDING_ADD;
	quote.askSide.orderStatus = PENDING_ADD;

    quote.createTriggerTime = _eventTriggerTime;
	if (!_reverseOrderModeFlag)
	{
		quote.bidSide.price = _bidP;
		quote.askSide.price = _askP;
		quote.bidSide.volumeOriginalTotal = _lots;
		quote.askSide.volumeOriginalTotal = _lots;
		strcpy(quote.comments, _comments.c_str());
        quote.createTriggerEvent = _currentTriggerEvent;
	}
	else
	{
		quote.bidSide.price = _revBidP;
		quote.askSide.price = _revAskP;
		quote.bidSide.volumeOriginalTotal = min(maxV, _revBidV);
		quote.askSide.volumeOriginalTotal = min(maxV, _revAskV);
		switch (_reverseSide)
		{
		case LONG_:
			strcpy(quote.comments, "BidReverse");
            quote.createTriggerEvent = TriggerEvent::BidReverse;
			break;
		case SHORT_:
			strcpy(quote.comments, "AskReverse");
            quote.createTriggerEvent = TriggerEvent::AskReverse;
			break;
		default:
			return false;
		}
	}
	if (quote.bidSide.volumeOriginalTotal <= 0 || quote.askSide.volumeOriginalTotal <= 0)
	{
		return false;
	}
	if (isnan(quote.bidSide.price) || isnan(quote.askSide.price)
		||quote.bidSide.price < _pInstrument->lowerLimit || quote.bidSide.price > _pInstrument->upperLimit
		|| quote.askSide.price < _pInstrument->lowerLimit || quote.askSide.price > _pInstrument->upperLimit)
	{
		return false;
	}

	OpenClose ocBid = getOpenClose(_pInstrument, LONG_, _lots);
	OpenClose ocAsk = getOpenClose(_pInstrument, SHORT_, _lots);
	quote.bidSide.openClose = ocBid;
	quote.askSide.openClose = ocAsk;

	quote.bidSide.volumeTotal = quote.bidSide.volumeOriginalTotal;
	quote.askSide.volumeTotal = quote.askSide.volumeOriginalTotal;
	quote.bidSide.volumeTraded = 0;
	quote.askSide.volumeTraded = 0;
	STRNCPY(quote.instrumentId, _pInstrument->instrumentId, sizeof(quote.instrumentId));
    quote.pInstrument = _pInstrument;
	quote.level = _level;
	quote.strategyId = _strategyId;
	quote.portfolioId = _portfolioId;

	if (_pInstrument->platformService == nullptr) return false;

	quote.platformId = _pInstrument->platformService->getPlatformId();
	quote.orderMotive = OrderMotive::MarketMaking;
	quote.strategyLocalId = internalQuoteId;
	quote.exchangeId = _pInstrument->exchangeId;
	quote.prevInternalId = _pPreQuote ? _pPreQuote->internalId : -1;
	STRCPY(quote.quoteRequestId, "");
	quote.sender = this;

	if (isnan(quote.bidSide.price) || isnan(quote.askSide.price))
	{
		return false;
	}
	if (sendQuote(quote))
	{   
		STRATEGY_ASYNC_LOG_INFO(_logger, "sendQuoteOut", getNowTimeNs());

		_pQuote = &quote;

        //开始插入排队队列
		_pQuoteBidQueueItem = -1;
		_pQuoteAskQueueItem = -1;
		_pQuoteBidQueueCum = -1;
		_pQuoteAskQueueCum = -1;

        getBidQueueRank(maker, maker, &quote, _pBidOrder, _pQuoteBidQueueItem, _pQuoteBidQueueCum);
        getAskQueueRank(maker, maker, &quote, _pAskOrder, _pQuoteAskQueueItem, _pQuoteAskQueueCum);

		if (_pQuoteBidQueueItem >= 0 && _pQuoteAskQueueItem >= 0)
        {
            STRATEGY_ASYNC_MKV_LOG_START(_logger);
            STRATEGY_ASYNC_MKV_LOG_ADD("_pQuoteBidQueueItem", _pQuoteBidQueueItem);
            STRATEGY_ASYNC_MKV_LOG_ADD("_pQuoteBidQueueCum", _pQuoteBidQueueCum);
            STRATEGY_ASYNC_MKV_LOG_ADD("_pQuoteAskQueueItem", _pQuoteAskQueueItem);
            STRATEGY_ASYNC_MKV_LOG_ADD("_pQuoteAskQueueCum", _pQuoteAskQueueCum);
            STRATEGY_ASYNC_MKV_LOG_END("update Queue");
        }
		return true;
	}
	else
	{
		return false;
	}
}

bool FutureMMStrategy::doSendOrder()
{
	int maxV = _maxV;

	if (_pBidOrder || _pAskOrder) return false;

	Order bidOrder;
	if (!_reverseOrderModeFlag)
	{
		bidOrder.price = _bidP;
		bidOrder.volumeOriginalTotal = _lots;
		//strcpy(bidOrder.comments, "MM");
        //bidOrder.createTriggerEvent = TriggerEvent::MM;
		strcpy(bidOrder.comments, _comments.c_str());
		bidOrder.createTriggerEvent = _currentTriggerEvent;
	}
	else
	{
		bidOrder.price = _revBidP;
		bidOrder.volumeOriginalTotal = min(maxV, _revBidV);
		if (_reverseSide == LongShort::LONG_)
		{
			strcpy(bidOrder.comments, "Reverse");
            bidOrder.createTriggerEvent = TriggerEvent::Reverse;
		}
		else
		{
			//strcpy(bidOrder.comments, "MM");
            //bidOrder.createTriggerEvent = TriggerEvent::MM;
			strcpy(bidOrder.comments, _comments.c_str());
			bidOrder.createTriggerEvent = _currentTriggerEvent;
		}
	}
	bidOrder.longShort = LONG_;
	bidOrder.openClose = getOpenClose(_pInstrument, LONG_, _lots);
	STRNCPY(bidOrder.instrumentId, _pInstrument->instrumentId, sizeof(bidOrder.instrumentId));
    bidOrder.pInstrument = _pInstrument;
	bidOrder.orderType = LIMIT;
	bidOrder.matchCondition = GFD;
	bidOrder.exchangeId = _pInstrument->exchangeId;

	Order askOrder;
	if (!_reverseOrderModeFlag)
	{
		askOrder.price = _askP;
		askOrder.volumeOriginalTotal = _lots;
		//strcpy(askOrder.comments, "MM");
        //askOrder.createTriggerEvent = TriggerEvent::MM;
		strcpy(askOrder.comments, _comments.c_str());
		askOrder.createTriggerEvent = _currentTriggerEvent;
	}
	else
	{
		askOrder.price = _revAskP;
		askOrder.volumeOriginalTotal = min(maxV, _revAskV);
		if (_reverseSide == LongShort::SHORT_)
		{
			strcpy(askOrder.comments, "Reverse");
            askOrder.createTriggerEvent = TriggerEvent::Reverse;
		}
		else
		{
			//strcpy(askOrder.comments, "MM");
            //askOrder.createTriggerEvent = TriggerEvent::MM;
			strcpy(askOrder.comments, _comments.c_str());
			askOrder.createTriggerEvent = _currentTriggerEvent;

		}
	}
	askOrder.longShort = SHORT_;
	askOrder.openClose = getOpenClose(_pInstrument, SHORT_, _lots);
	STRNCPY(askOrder.instrumentId, _pInstrument->instrumentId, sizeof(askOrder.instrumentId));
    askOrder.pInstrument = _pInstrument;
	askOrder.orderType = LIMIT;
	askOrder.matchCondition = GFD;
	askOrder.exchangeId = _pInstrument->exchangeId;

	if (bidOrder.volumeOriginalTotal <= 0 || askOrder.volumeOriginalTotal <= 0)
	{
		return false;
	}
	if (isnan(bidOrder.price) || isnan(askOrder.price)
		|| bidOrder.price < _pInstrument->lowerLimit || bidOrder.price > _pInstrument->upperLimit
		|| askOrder.price < _pInstrument->lowerLimit || askOrder.price > _pInstrument->upperLimit)
	{
		return false;
	}

	STRATEGY_ASYNC_LOG_INFO(_logger, "sendOrderIn", getNowTimeNs());
	_pBidOrder = sendOrderWithoutInternalOrderId(bidOrder, _level);
	_pAskOrder = sendOrderWithoutInternalOrderId(askOrder, _level);
	STRATEGY_ASYNC_LOG_INFO(_logger, "sendOrderOut", getNowTimeNs());

	//开始插入排队队列
	_pQuoteBidQueueItem = -1;
	_pQuoteAskQueueItem = -1;
	_pQuoteBidQueueCum = -1;
	_pQuoteAskQueueCum = -1;

	getBidQueueRank(maker, maker, _pQuote, &bidOrder, _pQuoteBidQueueItem, _pQuoteBidQueueCum);
	getAskQueueRank(maker, maker, _pQuote, &askOrder, _pQuoteAskQueueItem, _pQuoteAskQueueCum);

	if (_pQuoteBidQueueItem >= 0 && _pQuoteAskQueueItem >= 0)
    {
        STRATEGY_ASYNC_MKV_LOG_START(_logger);
        STRATEGY_ASYNC_MKV_LOG_ADD("_pQuoteBidQueueItem", _pQuoteBidQueueItem);
        STRATEGY_ASYNC_MKV_LOG_ADD("_pQuoteBidQueueCum", _pQuoteBidQueueCum);
        STRATEGY_ASYNC_MKV_LOG_ADD("_pQuoteAskQueueItem", _pQuoteAskQueueItem);
        STRATEGY_ASYNC_MKV_LOG_ADD("_pQuoteAskQueueCum", _pQuoteAskQueueCum);
        STRATEGY_ASYNC_MKV_LOG_END("update Queue");
    }

	return _pBidOrder || _pAskOrder;
}

bool FutureMMStrategy::easySendOrder(Order& order_)
{
    STRATEGY_ASYNC_MKV_LOG_START(_logger);
    STRATEGY_ASYNC_MKV_LOG_ADD("internalId", order_.internalId);
    STRATEGY_ASYNC_MKV_LOG_ADD("strategyLocalId", order_.strategyLocalId);
    STRATEGY_ASYNC_MKV_LOG_ADD("_basis_long", _basis_long);
    STRATEGY_ASYNC_MKV_LOG_ADD("_basis_short", _basis_short);
    STRATEGY_ASYNC_MKV_LOG_END("策略准备下单");
    return sendOrder(order_);
}

bool FutureMMStrategy::sendMonoOrder(Instrument* pInstrument, double orderPrice, LongShort longShort, int volume, MatchCondition mc, string comments)
{
	if (pInstrument == nullptr) return false;
	int volumeToSendTotal = volume;
	int volumeAllowed = pInstrument->exchangeId == ExchangeId::CZCE ? 19 : 49;
	int volumeToSend = volumeToSendTotal>= volumeAllowed ? volumeAllowed : volumeToSendTotal;
	volumeToSendTotal = volumeToSendTotal - volumeToSend;
	bool ret=true;

	while ((volumeToSend > 0)&&ret) {
		auto id = orderIdGenerator++;
		if (volume == 0) {
			return false;
		}
		Order& monoOrder = _orderFeedsByInternalOrderId[id];
		monoOrder.longShort = longShort;
		monoOrder.price = orderPrice;
		monoOrder.volumeOriginalTotal = volumeToSend;
		STRCPY(monoOrder.instrumentId, pInstrument->instrumentId);
		monoOrder.pInstrument = pInstrument;
		monoOrder.openClose = OpenClose::AUTO_OPEN_CLOSE;
		monoOrder.orderType = LIMIT;
		monoOrder.matchCondition = mc;
		monoOrder.exchangeId = pInstrument->exchangeId;
		monoOrder.strategyLocalId = id;
		STRCPY(monoOrder.comments, comments.c_str());

		ret = easySendOrder(monoOrder);
		volumeToSend = volumeToSendTotal >= volumeAllowed ? volumeAllowed : volumeToSendTotal;
		volumeToSendTotal = volumeToSendTotal - volumeToSend;
	}
	return ret;
    
}
    
void FutureMMStrategy::doReset()
{
	if (_useQuote)
	{
		_pQuote = _pPreQuote;
		_pPreQuote = nullptr;
	}
	else
	{
		_pBidOrder = nullptr;
		_pAskOrder = nullptr;
	}
}

bool FutureMMStrategy::doCounterReset()
{
	if (_pPreQuote) return false;

	_pPreQuote = _pQuote;
	_pQuote = nullptr;
	return true;
}


bool FutureMMStrategy::checkNeedDelete()
{
	if (_pInstrument->tradingStatus != InstrumentTradingStatus::Trading)
    {
		return false;
	}
	if (_pInstrument->bidSideTradingFlag[_level] == 0
		|| _pInstrument->askSideTradingFlag[_level] == 0
		|| _pInstrument->retries[_level] >= _pInstrument->maxRetries[_level]
		|| _pInstrument->bidSideTraded[_level] >= _pInstrument->bidSideTradesAllowed[_level]
		|| _pInstrument->askSideTraded[_level] >= _pInstrument->askSideTradesAllowed[_level])
	{
		if (_reverseOrderModeFlag)
		{
			_reverseOrderModeFlag = false;
			_isReverseOrderSent = false;
		}
		return true;
	}

	int edge = _edge;
	if (_reverseOrderModeFlag)
	{
		if (_isReverseOrderSent)
		{
			switch (_reverseSide)
			{
			case LongShort::LONG_:
				if (abs(_fair - _revBidP) > edge * _tick * 0.5)
				{
					_reverseOrderModeFlag = false;
					_isReverseOrderSent = false;
					return true;
				}
				break;
			case LongShort::SHORT_:
				if (abs(_fair - _revAskP) > edge * _tick * 0.5)
				{
					_reverseOrderModeFlag = false;
					_isReverseOrderSent = false;
					return true;
				}
				break;
			default:
				break;
			}
		}
		else
		{
			return true;
		}
	}
	else
	{
		if (_useQuote)
		{
			if (_pQuote
				&& (_pQuote->createTriggerEvent == TriggerEvent::BidReverse
					|| _pQuote->createTriggerEvent == TriggerEvent::AskReverse))
			{
				return true;
			}
		}
		else
		{
			if ((_pBidOrder && _pBidOrder->createTriggerEvent == TriggerEvent::Reverse)
				|| (_pAskOrder && _pAskOrder->createTriggerEvent == TriggerEvent::Reverse))
			{
				return true;
			}
		}
	}
	if (_useQuote)
	{
		if (_pQuote)
		{
			auto askQuoteResidualVolume = max(_pQuote->askSide.volumeOriginalTotal - _pQuote->askSide.volumeTraded, 0);
			auto bidQuoteResidualVolume = max(_pQuote->bidSide.volumeOriginalTotal - _pQuote->bidSide.volumeTraded, 0);
			bool ret = askQuoteResidualVolume < _lots
				|| bidQuoteResidualVolume < _lots
				|| abs(_bidP - _pQuote->bidSide.price) > EPSILON_FOR_EQUALITY_COMPARISON
				|| abs(_askP - _pQuote->askSide.price) > EPSILON_FOR_EQUALITY_COMPARISON
				|| !_isQuoting;
			ret = ret || cancelByTimeFlag;
			if (_isBetter) ret = ret || !checkForBetter(_pQuote->bidSide.price,_pQuote->askSide.price);
			if (_newEventFlag || (!_newEventFlag && ret))
			{
                STRATEGY_ASYNC_MKV_LOG_START(_logger);
                STRATEGY_ASYNC_MKV_LOG_ADD("ret", ret);
                STRATEGY_ASYNC_MKV_LOG_ADD("mbidcount", _mBid.getCount());
                STRATEGY_ASYNC_MKV_LOG_ADD("bidP", _bidP);
                STRATEGY_ASYNC_MKV_LOG_ADD("askP", _askP);
                STRATEGY_ASYNC_MKV_LOG_ADD("bidSide.price", _pQuote->bidSide.price);
                STRATEGY_ASYNC_MKV_LOG_ADD("askSide.price", _pQuote->askSide.price);
                STRATEGY_ASYNC_MKV_LOG_ADD("askQuoteResidualVolume", askQuoteResidualVolume);
                STRATEGY_ASYNC_MKV_LOG_ADD("bidQuoteResidualVolume:", bidQuoteResidualVolume);
                STRATEGY_ASYNC_MKV_LOG_ADD("lots", _lots);
                STRATEGY_ASYNC_MKV_LOG_ADD("isQuoting", _isQuoting);
                STRATEGY_ASYNC_MKV_LOG_ADD("cancelByTimeFlag", cancelByTimeFlag);
                STRATEGY_ASYNC_MKV_LOG_ADD("_newEventFlag", _newEventFlag);
                STRATEGY_ASYNC_MKV_LOG_ADD("!checkForBetter", !checkForBetter(_pQuote->bidSide.price, _pQuote->askSide.price));
                STRATEGY_ASYNC_MKV_LOG_END("checkNeedDelete");

				_newEventFlag = false;
			}
			if (ret && _reverseOrderModeFlag && _isReverseOrderSent)
			{
				_reverseOrderModeFlag = false;
				_isReverseOrderSent = false;
			}
			return ret;
		}
		else
		{
			STRATEGY_ASYNC_LOG_INFO(_logger, "checkNeedDelete", 0);
			return false;
		}
	}
	else
	{
		bool bidNeedDeleteFlag = false;
		if (_pBidOrder)
		{
			auto residualVolume = max(_pBidOrder->volumeOriginalTotal - _pBidOrder->volumeTraded, 0);
			bidNeedDeleteFlag = residualVolume < _lots
				|| abs(_bidP - _pBidOrder->price) > EPSILON_FOR_EQUALITY_COMPARISON
				|| !_isQuoting;
			bidNeedDeleteFlag = bidNeedDeleteFlag || cancelByTimeFlag;
			if (_isBetter) bidNeedDeleteFlag = (bidNeedDeleteFlag || _pBidOrder->price >= maker.bid_price[0]);
			if (_newEventFlag || (!_newEventFlag && bidNeedDeleteFlag))
			{
                STRATEGY_ASYNC_MKV_LOG_START(_logger);
                STRATEGY_ASYNC_MKV_LOG_ADD("mbidcount", _mBid.getCount());
                STRATEGY_ASYNC_MKV_LOG_ADD("bidNeedDeleteFlag", bidNeedDeleteFlag);
                STRATEGY_ASYNC_MKV_LOG_ADD("bidP", _bidP);
                STRATEGY_ASYNC_MKV_LOG_ADD("bidSide.price", _pBidOrder->price);
                STRATEGY_ASYNC_MKV_LOG_ADD("residualVolume", residualVolume);
                STRATEGY_ASYNC_MKV_LOG_ADD("lots", _lots);
                STRATEGY_ASYNC_MKV_LOG_ADD("isQuoting", _isQuoting);
                STRATEGY_ASYNC_MKV_LOG_ADD("cancelByTimeFlag", cancelByTimeFlag);
                STRATEGY_ASYNC_MKV_LOG_ADD("_newEventFlag", _newEventFlag);
                STRATEGY_ASYNC_MKV_LOG_ADD("checkForBetter", _pBidOrder->price >= maker.bid_price[0]);
                STRATEGY_ASYNC_MKV_LOG_END("checkNeedDelete");
			}
		}
		else
		{
			if (_newEventFlag)
			{
                STRATEGY_ASYNC_MKV_LOG_START(_logger);
                STRATEGY_ASYNC_MKV_LOG_ADD("mbidcount", _mBid.getCount());
                STRATEGY_ASYNC_MKV_LOG_ADD("bidNeedDeleteFlag", 0);
                STRATEGY_ASYNC_MKV_LOG_END("checkNeedDelete");
			}
		}

		bool askNeedDeleteFlag = false;
		if (_pAskOrder)
		{
			auto residualVolume = max(_pAskOrder->volumeOriginalTotal - _pAskOrder->volumeTraded, 0);
			askNeedDeleteFlag = residualVolume < _lots
				|| abs(_askP - _pAskOrder->price) > EPSILON_FOR_EQUALITY_COMPARISON
				|| !_isQuoting;
			askNeedDeleteFlag = askNeedDeleteFlag || cancelByTimeFlag;
			if (_isBetter) askNeedDeleteFlag = (askNeedDeleteFlag || _pAskOrder->price <= maker.ask_price[0]);
			if (_newEventFlag || (!_newEventFlag && askNeedDeleteFlag))
			{
                STRATEGY_ASYNC_MKV_LOG_START(_logger);
                STRATEGY_ASYNC_MKV_LOG_ADD("mbidcount", _mBid.getCount());
                STRATEGY_ASYNC_MKV_LOG_ADD("askNeedDeleteFlag", askNeedDeleteFlag);
                STRATEGY_ASYNC_MKV_LOG_ADD("_askP", _askP);
                STRATEGY_ASYNC_MKV_LOG_ADD("askSide.price", _pAskOrder->price);
                STRATEGY_ASYNC_MKV_LOG_ADD("residualVolume", residualVolume);
                STRATEGY_ASYNC_MKV_LOG_ADD("_lots", _lots);
                STRATEGY_ASYNC_MKV_LOG_ADD("_isQuoting", _isQuoting);
                STRATEGY_ASYNC_MKV_LOG_ADD("cancelByTimeFlag", cancelByTimeFlag);
                STRATEGY_ASYNC_MKV_LOG_ADD("_newEventFlag", _newEventFlag);
                STRATEGY_ASYNC_MKV_LOG_ADD("checkForBetter", _pAskOrder->price <= maker.ask_price[0]);
                STRATEGY_ASYNC_MKV_LOG_END("checkNeedDelete");
			}
		}
		else
		{
			if (_newEventFlag)
			{
                STRATEGY_ASYNC_MKV_LOG_START(_logger);
                STRATEGY_ASYNC_MKV_LOG_ADD("mbidcount", _mBid.getCount());
                STRATEGY_ASYNC_MKV_LOG_ADD("askNeedDeleteFlag", 0);
                STRATEGY_ASYNC_MKV_LOG_END("checkNeedDelete");
			}
		}
		auto ret = bidNeedDeleteFlag || askNeedDeleteFlag;
		if (ret && _reverseOrderModeFlag && _isReverseOrderSent)
		{
			_reverseOrderModeFlag = false;
			_isReverseOrderSent = false;
		}
		_newEventFlag = false;
		return ret;
	}
}

FutureMMStrategy::SimpleOrderStatus FutureMMStrategy::getSimpleMMOrderStatus()
{
	return _useQuote ? getSimpleOrderStatus(_pQuote) : getSyntheticOrderStatus(_pAskOrder, _pBidOrder);
}

bool FutureMMStrategy::checkCanSend()
{
	if (_pInstrument->bidSideTradingFlag[_level] == 0
		|| _pInstrument->askSideTradingFlag[_level] == 0
		|| _pInstrument->retries[_level] >= _pInstrument->maxRetries[_level]
		|| _pInstrument->bidSideTraded[_level] >= _pInstrument->bidSideTradesAllowed[_level]
		|| _pInstrument->askSideTraded[_level] >= _pInstrument->askSideTradesAllowed[_level]
		|| _pInstrument->tradingStatus != InstrumentTradingStatus::Trading)
	{
		return false;
	}

	//int edge = _edge;
	bool ret =  _bidP < _makerUpperLimit
		&& _bidP > _makerLowerLimit
		&& _askP < _makerUpperLimit
		&& _askP > _makerLowerLimit
		&& _isQuoting;

	if (!_useReferPricing)
    {
        ret = ret && _mBid.getCount() > 5;
    }
	else if(_useReferPricing)
    {
        int inverseAlpha = 0;
        // if (0 != _alpha)
        if (_alpha > EPSILON_FOR_EQUALITY_COMPARISON)
        {
            inverseAlpha = 1 / _alpha;
        }
        ret = ret && _ewmaCount > (10 + inverseAlpha);
        ret = ret && !_useTakerMode ;
    }

	ret = ret && !cancelByTimeFlag;
	if (_isBetter) { ret = ret && checkForBetter(_bidP, _askP); }
	if (_newEventFlag || (!_newEventFlag && ret))
	{
        STRATEGY_ASYNC_MKV_LOG_START(_logger);
        STRATEGY_ASYNC_MKV_LOG_ADD("ret", ret);
        STRATEGY_ASYNC_MKV_LOG_ADD("_bidP", _bidP);
        STRATEGY_ASYNC_MKV_LOG_ADD("_askP", _askP);
        STRATEGY_ASYNC_MKV_LOG_ADD("upper_limit", _makerUpperLimit);
        STRATEGY_ASYNC_MKV_LOG_ADD("lower_limit", _makerLowerLimit);
        STRATEGY_ASYNC_MKV_LOG_ADD("_isQuoting", _isQuoting);
        STRATEGY_ASYNC_MKV_LOG_ADD("_edge", _edge);
        STRATEGY_ASYNC_MKV_LOG_ADD("_newEventFlag", _newEventFlag);
        STRATEGY_ASYNC_MKV_LOG_ADD("cancelByTimeFlag", cancelByTimeFlag);
        STRATEGY_ASYNC_MKV_LOG_ADD("checkForBetter", checkForBetter(_bidP, _askP));
        STRATEGY_ASYNC_MKV_LOG_END("checkCanSend");

		_newEventFlag = false;
	}
	return ret;
}

bool FutureMMStrategy::checkForBetter(PriceType bid, PriceType ask) {
	return ((ask>maker.ask_price[0]) && (bid < maker.bid_price[0]));

}


bool FutureMMStrategy::makerEventLogicChain()
{
	int reverseLastPeriods = _reverseLastPeriods;
	switch (_makerTradingStatus)
	{
	case MakerEventLogicChain::Ready: //处理所有新事件
		if (_reverseOrderModeFlag && _isMakerChanging && ++_reverseLastPeriodsCount > reverseLastPeriods) //反手tick完成,没有新事件
		{
			_reverseOrderModeFlag = false;
			_isReverseOrderSent = false;
		}
        if (_useConditionalReverse && _pInstrument->exchangeId != ExchangeId::DCE && _reverseOrderList.size()>0)
        {
            _makerTradingStatus = MakerEventLogicChain::Hedging;
            return false;
        }
		if (_isMakerChanging || _isSVMSignalChanging || _isOrderbookModified)
		{
			updateAutoCloseMode();  //检查临近收盘
			makerFilter();  //检查风控条件
			//refreshPrice();  //定价

            _newEventFlag = true;  //_newEventFlag 只是打印log使用
			_isMakerChanging = false;
			_isSVMSignalChanging = false;
			_isOrderbookModified = false;
			_makerTradingStatus = MakerEventLogicChain::CheckHedge;
			return false;
		}

		if (_reverseOrderModeFlag && !_isReverseOrderSent)
		{
			_newEventFlag = true;
            _makerTradingStatus = MakerEventLogicChain::Quoting;
			return false;
		}

		if (cancelByTimeChangeFlag)
		{
			_newEventFlag = true;
			cancelByTimeChangeFlag = false;
            _makerTradingStatus = MakerEventLogicChain::Quoting;
            return false;
		}

        if (_use_refer_trade_info && _fair_refer_on_trade_flag && _fair_refer_trade_4quoting)
        {
            _newEventFlag = true;
            _fair_refer_trade_4quoting = false;
			_refer_trade_after_firstPack = true;
            if (_predict_direction==0)
			{
                _makerTradingStatus = MakerEventLogicChain::Quoting;
            }
            else
			{
                _makerTradingStatus = MakerEventLogicChain::FAK;
				_predict_direction = 0; //防止反复FAK
            }
            return false;
        }
        if (!_tradedInTick)
        {
            if (_predict_direction==0)
			{
                _makerTradingStatus = MakerEventLogicChain::Quoting;
            }
            else
			{
                _makerTradingStatus = MakerEventLogicChain::FAK;
				_predict_direction = 0; //防止反复FAK
            }
            return true;
        }
		return true;
		break;
	case MakerEventLogicChain::CheckHedge:
		if (checkHedge())
		{
			_makerTradingStatus = MakerEventLogicChain::CancelQuoteForHedging;
			return false;
		}
		else if (!_useReferPricing) 
		{
            _makerTradingStatus = MakerEventLogicChain::Ready;
			return false; //继续其他信息解读
		}
		else 
		{  //使用主力定价模式，maker订单薄改动，策略不再继续报价
            _makerTradingStatus = MakerEventLogicChain::Ready;
			return false;//继续其他信息解读
		}
		break;
	case MakerEventLogicChain::CancelQuoteForHedging:
		if (doCancelAll()) //一直到全部撤单完成才true
		{
			_makerTradingStatus = MakerEventLogicChain::Hedging;
			return false;
		}
		break;
	case MakerEventLogicChain::Hedging:
		switch (auto hedgeOrderStatus = getSimpleOrderStatus(_pHedgeOrder); hedgeOrderStatus)
		{
		case SimpleOrderStatus::Ready:
			if (!doSendHedge()) //通信打断
			{
				// 发单不成功不再循环
				//_makerTradingStatus = MakerEventLogicChain::Quoting;
				_makerTradingStatus = MakerEventLogicChain::Finish; //对冲之后（可能成交），重新定价再报价
				return true;
			}
			break;
		case SimpleOrderStatus::Terminated:
			_pHedgeOrder = nullptr;
			//_makerTradingStatus = MakerEventLogicChain::Quoting;
			_makerTradingStatus = MakerEventLogicChain::Finish; //对冲之后（可能成交），重新定价再报价
			return false;
			break;
		default:
			break;
		}
		break;
    case MakerEventLogicChain::FAK:
            PriceType fakPrice;
            if (!isnan(_askP)&&(_askP!=0)){ //send ask fak
                fakPrice = _askP;
                int lots = fakPrice <= maker.bid_price[0]? (_useTakerMode? min(getCumulativeBidVolume(maker, fakPrice),_maxPos+_net): min(_maxPos+_net, _lots)): 0;

                sendMonoOrder(_pInstrument, fakPrice, LongShort::SHORT_, lots, FAK, _comments);
            }
            if (!isnan(_bidP)&&(_bidP!=0)){
                fakPrice = _bidP;
                int lots = fakPrice >= maker.ask_price[0]? (_useTakerMode? min(getCumulativeAskVolume(maker, fakPrice),_maxPos-_net): min(_maxPos-_net, _lots)): 0;

                sendMonoOrder(_pInstrument, fakPrice, LongShort::LONG_, lots, FAK, _comments);
            }
            _makerTradingStatus = MakerEventLogicChain::Quoting;
            return false;
    case MakerEventLogicChain::Quoting: //由解耦合函数运行
            return true;
	case MakerEventLogicChain::Finish:  //主要负责储存变量
		lastMaker.timepoint = steady_clock::now();
		lastMaker.net = _net;
		//lastMaker.tick = maker;
		_makerTradingStatus = MakerEventLogicChain::Ready;
		return false;
		break;
	default:
		break;
	}
	return true;
}

void FutureMMStrategy::processQuoting() //解耦合报单函数，TODO变为报单线程
{
	switch (auto quoteStatus = getSimpleMMOrderStatus(); quoteStatus)
	{
        case SimpleOrderStatus::Ready:
            if (!checkCanSend())
            {
                // 不满足条件分支不再循环
                _makerTradingStatus = MakerEventLogicChain::Finish;
                return;
            }
            if (!doSend())
            {
                if (_reverseOrderModeFlag)
                {
                    _reverseOrderModeFlag = false;
                    _isReverseOrderSent = false;
                }
                // 发单不成功不再循环
                _makerTradingStatus = MakerEventLogicChain::Finish;
                return;
            }
            else
            {
                if (_reverseOrderModeFlag)
                {
                    _isReverseOrderSent = true;
                }
                _makerTradingStatus = MakerEventLogicChain::Finish;
                return;
            }
            break;
        case SimpleOrderStatus::ExchangeOrder:
        case SimpleOrderStatus::PendingAdd:  //触发情景: 主力探测连续击穿
            if (!checkNeedDelete())
            {
                // 不满足条件分支不再循环
                _makerTradingStatus = MakerEventLogicChain::Finish;
                return;
            }
            if (!_isQuoteDeleteRequired && _useQuote && checkCanSend() && doCounterReset())
            {
                if (!doSend())
                {
                    doReset();
                    doCancelAll();
                    if (_reverseOrderModeFlag)
                    {
                        _reverseOrderModeFlag = false;
                        _isReverseOrderSent = false;
                    }
                }
                else
                {
                    if (_reverseOrderModeFlag)
                    {
                        _isReverseOrderSent = true;
                    }
                    _makerTradingStatus = MakerEventLogicChain::Finish;
                    return;
                }
            }
            else
            {
                // 防止顶单过程中撤prequtoe
                if (_pPreQuote == NULL)
                {
                    doCancelAll();
                }
            }
            break;
		case SimpleOrderStatus::Terminated:
			doReset();
			if (_reverseOrderModeFlag && _isReverseOrderSent)
			{
				_reverseOrderModeFlag = false;
				_isReverseOrderSent = false;
			}
			_makerTradingStatus = MakerEventLogicChain::Finish;
			return;
		default:
			break;
    }
}

void FutureMMStrategy::referFilter()
{
	VolumeType safeVolume = _safeVolume;
	int referLiquidityPauseTick = _referLiquidityPauseTick;
	int referLiquidityPausePeriod = _referLiquidityPausePeriod;
    if (_pBaseInstrument && !_isQuoting) {
        if (_pauseCount < _rCount)
        {
            _isQuoting = true;
            STRATEGY_ASYNC_LOG_WARN(_logger, "pause finish");
            makerFilter(); //makerFilter 如果不满足，则又会开始pause
        }
}

if (_pBaseInstrument && _isQuoting)
{
	if (refer.ask_volume[0] > 0 && refer.bid_volume[0] > 0 &&
		(refer.bid_price[0] > _referUpperLimit - 5 * _tick
			|| refer.ask_price[0] < _referLowerLimit + 5 * _tick))
	{
		_isQuoting = false;
		_pauseCount = _rCount + 300;
		STRATEGY_ASYNC_LOG_WARN(_logger, "price limit pause");
		return;
	}

	if (_rCount > 5
		&& (refer.ask_price[0] < lastRefer.tick.bid_price[0] - _tick
			|| refer.bid_price[0] > lastRefer.tick.ask_price[0] + _tick))
	{
		_isQuoting = false;
		_pauseCount = _rCount + 1;
		STRATEGY_ASYNC_LOG_WARN(_logger, "refer cross limit pause, GapRisk");
		return;
	}

	auto askRefer = getAsk5(refer, safeVolume, _tick);
	auto bidRefer = getBid5(refer, safeVolume, _tick);
	if (askRefer.price - bidRefer.price > referLiquidityPauseTick * _tick
		&& referLiquidityPausePeriod > 0)
	{
		_isQuoting = false;
		_pauseCount = _rCount + referLiquidityPausePeriod;
		STRATEGY_ASYNC_LOG_WARN(_logger, "refer liquidity pause, check refer...");
		return;
	}
}
}

bool FutureMMStrategy::referEventLogicChain()
{
	switch (_referTradingStatus)
	{
	case ReferEventLogicChain::Ready:
		if (_isReferChanging)
		{
			if (_useReferPricing)
			{
				onTheoPricing(); //定theo
			}
			_rCount++;
			_isReferChanging = false;
			_referTradingStatus = _useSVMSignal ? ReferEventLogicChain::SVMProcess : ReferEventLogicChain::Filter;
			return false;
		}
		break;
	case ReferEventLogicChain::SVMProcess:
		SVMProcess();
		_referTradingStatus = ReferEventLogicChain::Filter;
		return false;
		break;
	case ReferEventLogicChain::Filter:
		referFilter();
		_referTradingStatus = ReferEventLogicChain::Finish;
		return false;
		break;
	case ReferEventLogicChain::Finish:
		lastRefer.timepoint = steady_clock::now();
		lastRefer.net = _net;
		lastRefer.tick = refer;
		_referTradingStatus = ReferEventLogicChain::Ready;
		return false;
		break;
	default:
		break;
	}
	return true;
}

void FutureMMStrategy::onEWMA(FutureMM::TransferedMarketData tick, bool isMaker) {

	int inverseAlpha = 0;
	int time_interval;

	if (_alpha > EPSILON_FOR_EQUALITY_COMPARISON)
	{
		inverseAlpha = 1 / _alpha;
	}

	if (_rCount > 10 && validTick(maker))
	{
		//有流动性才更新basis, ewma 
		if (isMaker)
		{
			// 做市合约行情
			time_interval = (tick.datetime - refer.datetime) / 1e+6; //转ms
		}
		else
		{
			// 主力合约行情
			time_interval = (tick.datetime - maker.datetime) / 1e+6; //转ms
		}

		if (time_interval > 10)
		{
			//两个行情差距太远，无法计算basis
			return;
		}
		
		_basis = _fair - _fair_refer;
		if (isnan(_ewma))
		{
			_ewma = _basis;
		}
		else
		{
			_ewma = (1 - _alpha) * _ewma + _alpha * _basis;
		}
		
		if (_ewmaCount < (30 + inverseAlpha))
		{
			_ewmaCount++;
		}

        STRATEGY_ASYNC_MKV_LOG_START(_logger);
        STRATEGY_ASYNC_MKV_LOG_ADD("_ewmaCount", _ewmaCount);
        STRATEGY_ASYNC_MKV_LOG_ADD("_fair_refer", _fair_refer);
        STRATEGY_ASYNC_MKV_LOG_ADD("_fair", _fair);
        STRATEGY_ASYNC_MKV_LOG_ADD("_basis", _basis);
        STRATEGY_ASYNC_MKV_LOG_ADD("_alpha", _alpha);
        STRATEGY_ASYNC_MKV_LOG_ADD("_ewma", _ewma);
        STRATEGY_ASYNC_MKV_LOG_ADD("time_interval", time_interval);
        STRATEGY_ASYNC_MKV_LOG_END("refer pricing");
	}
	else
	{
		if (_ewmaCount > 0)
		{
			_ewmaCount--;
		}
		//无流动性, _ewmaCount--, _ewmaCount [0, 10 + 1 / _alpha] 不报价
		
		if (!validTick(maker)) {
			_bidP = NAN; //不能正常定价的话，就不能使用之前的值
			_askP = NAN; //不能正常定价的话，就不能使用之前的值
		}
	}
}

void FutureMMStrategy::onFairRefer() {
	if (!_use_refer_trade_info || (_use_refer_trade_info && !_fair_refer_on_trade_flag))
	{
		//其余情况: _fair_refer已经在onReferTrade()改过了
		double microPrice = (refer.bid_price[0] * refer.ask_volume[0] + refer.ask_price[0] * refer.bid_volume[0]) / (refer.bid_volume[0] + refer.ask_volume[0]);

		double midPrice = (refer.bid_price[0] + refer.ask_price[0]) / 2;

		double medianPrice = (refer.last_price > refer.bid_price[0] && refer.last_price < refer.ask_price[0]) ? refer.last_price : refer.last_price <= refer.bid_price[0] ? refer.bid_price[0] : refer.ask_price[0];

		auto refer_trend_volume = _refer_trend_volume;
		int dv = refer.volume - lastRefer.tick.volume;
		int dt = refer.turnover - lastRefer.tick.turnover;
		double average_p = dv > 0 ? dt / dv / _mu : 0.0;
		double buy_sell_rate = 0.5;

		if (lastRefer.tick.ask_price[0] == lastRefer.tick.bid_price[0])
		{
			buy_sell_rate = 0.5;
		}
		else
		{
			buy_sell_rate = max(min((average_p - lastRefer.tick.bid_price[0]) / (lastRefer.tick.ask_price[0] - lastRefer.tick.bid_price[0]), 1.0), 0.0);
		}

		double buy_volume = dv * buy_sell_rate;
		double sell_volume = dv * (1 - buy_sell_rate);
		if (_predict_refer_trend && _rCount >= 2 &&
			(buy_volume > refer_trend_volume && refer.ask_volume[0] < refer_trend_volume) &&
			(sell_volume <= refer_trend_volume || refer.bid_volume[0] >= refer_trend_volume)) {
			_fair_refer = refer.ask_price[0];

            STRATEGY_ASYNC_MKV_LOG_START(_logger);
            STRATEGY_ASYNC_MKV_LOG_ADD("_fair_refer", _fair_refer);
            STRATEGY_ASYNC_MKV_LOG_ADD("dv", dv);
            STRATEGY_ASYNC_MKV_LOG_ADD("dt", dt);
            STRATEGY_ASYNC_MKV_LOG_ADD("average_p", average_p);
            STRATEGY_ASYNC_MKV_LOG_ADD("buy_sell_rate", buy_sell_rate);
            STRATEGY_ASYNC_MKV_LOG_ADD("buy_volume", buy_volume);
            STRATEGY_ASYNC_MKV_LOG_ADD("sell_volume", sell_volume);
            STRATEGY_ASYNC_MKV_LOG_ADD("refer_trend_volume", refer_trend_volume);
            STRATEGY_ASYNC_MKV_LOG_ADD("refer.ask_volume[0]", refer.ask_volume[0]);
            STRATEGY_ASYNC_MKV_LOG_ADD("refer.bid_volume[0]", refer.bid_volume[0]);
            STRATEGY_ASYNC_MKV_LOG_END("refer predict");

			_comments = "predict";
            _currentTriggerEvent = TriggerEvent::predict;
			_predict_direction = 1;
		}
		else if (_predict_refer_trend && _rCount >= 2 &&
			(sell_volume > refer_trend_volume && refer.bid_volume[0] < refer_trend_volume) &&
			(buy_volume <= refer_trend_volume || refer.ask_volume[0] >= refer_trend_volume)) {
			_fair_refer = refer.bid_price[0];

            STRATEGY_ASYNC_MKV_LOG_START(_logger);
            STRATEGY_ASYNC_MKV_LOG_ADD("_fair_refer", _fair_refer);
            STRATEGY_ASYNC_MKV_LOG_ADD("dv", dv);
            STRATEGY_ASYNC_MKV_LOG_ADD("dt", dt);
            STRATEGY_ASYNC_MKV_LOG_ADD("average_p", average_p);
            STRATEGY_ASYNC_MKV_LOG_ADD("buy_sell_rate", buy_sell_rate);
            STRATEGY_ASYNC_MKV_LOG_ADD("buy_volume", buy_volume);
            STRATEGY_ASYNC_MKV_LOG_ADD("sell_volume", sell_volume);
            STRATEGY_ASYNC_MKV_LOG_ADD("refer_trend_volume", refer_trend_volume);
            STRATEGY_ASYNC_MKV_LOG_ADD("refer.ask_volume[0]", refer.ask_volume[0]);
            STRATEGY_ASYNC_MKV_LOG_ADD("refer.bid_volume[0]", refer.bid_volume[0]);
            STRATEGY_ASYNC_MKV_LOG_END("refer predict");

			_comments = "predict";
            _currentTriggerEvent = TriggerEvent::predict;
			_predict_direction = -1;
		}
		else if (_fair_refer_calculator == 0)
		{
			//microPrice
			_fair_refer = microPrice;
			_comments = "MM";
            _currentTriggerEvent = TriggerEvent::MM;
			_predict_direction = 0;
		}
		else if (_fair_refer_calculator == 1)
		{
			//midPrice
			_fair_refer = midPrice;
			_comments = "MM";
            _currentTriggerEvent = TriggerEvent::MM;
			_predict_direction = 0;
		}
		else if (_fair_refer_calculator == 3)
		{
			//medianPrice
			_fair_refer = medianPrice;
			_comments = "MM";
            _currentTriggerEvent = TriggerEvent::MM;
			_predict_direction = 0;
		}
		else
		{
			//hybrid
			if (refer.ask_price[0] - refer.bid_price[0] > _tick)
			{
				//没有足够流动性,则midPrice
				_fair_refer = midPrice;
				_comments = "MM";
                _currentTriggerEvent = TriggerEvent::MM;
				_predict_direction = 0;
			}
			else
			{
				//有流动性,则microPrice
				_fair_refer = microPrice;
				_comments = "MM";
                _currentTriggerEvent = TriggerEvent::MM;
				_predict_direction = 0;
			}
		}
	}

	if (_predict_direction != 0 && _isQuoting)
	{
		//预测方向，停止报价，改为单边FAK
		_isQuoting = false;
		_pauseCount = _rCount + 1;
		STRATEGY_ASYNC_LOG_WARN(_logger, "refer predict pause, check refer...");
	}
}

void FutureMMStrategy::onTheoPricing()
{
	//refer pricing part
	_request_byEvent_count = 0; //一个新的事件最多可以触发10次报撤单

	double edge;
	if (_edgeType == 0) //fixedEdge
	{
		edge = _edge;
	}
	else //floatingEdge
	{
		auto marketSpread = (getAsk5(maker, _validVolume, 0).price - getBid5(maker, _validVolume, 0).price) / _tick;
		if (isnan(marketSpread)) {
			edge = NAN;
		}
		else {
			edge = max(int(_minEdge), int(marketSpread));

		}
	}

	int inverseAlpha = 0;
	if (_alpha > EPSILON_FOR_EQUALITY_COMPARISON)
	{
		inverseAlpha = 1 / _alpha;
	}

	if (_ewmaCount > (10 + inverseAlpha))
	{
		//再之后开始更新理论价, 订单位置.
		_theto = _fair_refer + _ewma;
        double adjustRatio;
        if (_alpha<=0 || _alpha>=1)
		{
            adjustRatio = 0.99;
        }
        else{
            adjustRatio = 1 - _alpha;
        }
        _pos_adjust_bid = _pos_adjust_bid < -0.1 ? _pos_adjust_bid*adjustRatio : 0.0;
        _pos_adjust_ask = _pos_adjust_ask > 0.1 ? _pos_adjust_ask*adjustRatio : 0.0;
        
        if (_predict_direction!=0)
		{
			//预测方向，停止报价，改为单边FAK
            if (_predict_direction>0)
			{
                if (!_useTakerMode)
                {
                    _bidP = _theto - 0.5 * _edge * _tick + _pos_adjust_bid; //使用fixedEdge，不管其他其他做市商Edge
                }
                else
				{
                    int bidEdge = _slowMACDPeriod;
                    _bidP = _theto - (0.5 * _edge + bidEdge) * _tick + _pos_adjust_bid; //使用fixedEdge+bidEdge，不管其他其他做市商Edge
                }
				_bidP = round2Tick(_bidP, _tick, RoundPolicy::RoundDown);
                _basis_long = _bidP - _fair_refer;
                _askP = NAN;
            }
            else
			{
                _bidP = NAN;
                if (!_useTakerMode)
                {
                    _askP = _theto + 0.5 * _edge * _tick + _pos_adjust_ask; //使用fixedEdge，不管其他其他做市商Edge
                }
                else{
                    int askEdge = _fastMACDPeriod;
                    _askP = _theto + (0.5 * _edge + askEdge) + _pos_adjust_ask; //使用fixedEdge+askEdge，不管其他其他做市商Edge
                }
				_askP = round2Tick(_askP, _tick, RoundPolicy::RoundUp);
                _basis_short = _askP - _fair_refer;
            }
        }
        else
		{
			//普通做市MM报价
            _bidP = _theto - 0.5 * edge * _tick + _pos_adjust_bid;
            _askP = _theto + 0.5 * edge * _tick + _pos_adjust_ask;
			_bidP = round2Tick(_bidP, _tick, RoundPolicy::RoundDown);
			_askP = round2Tick(_askP, _tick, RoundPolicy::RoundUp);
            if (_useInvisibleOrder2 && _deltaProtect != 0)
			{
				//delta 报价补偿开关，主力探测触发fairTradedMM或下一个MM 的delta报价补偿
                if (_deltaProtect>0)
				{
                    _askP = max(_askP, maker.ask_price[0]+_tick);
                    if (_currentTriggerEvent != TriggerEvent::fairTradedMM) _deltaProtect -= 1;
                }
                else
				{
                    _bidP = min(_bidP, maker.bid_price[0]-_tick);
                    if (_currentTriggerEvent != TriggerEvent::fairTradedMM) _deltaProtect += 1;
                }
            }
			if (_postOnly)
			{
				//_postOnly，永远不take市场
				_bidP = min(_bidP, maker.ask_price[0] - _tick);
				_askP = max(_askP, maker.bid_price[0] + _tick);
			}
        }
        
		if (_isAutoCloseMode)
		{
			_askP = isnan(_askP) ? NAN : max(_askP, maker.ask_price[0] + _tick);
			_bidP = isnan(_bidP) ? NAN : min(_bidP, maker.bid_price[0] - _tick);
		}
		if (_net >= _maxPos)
		{
			_bidP = isnan(_bidP) ? NAN : min(_bidP, maker.bid_price[0] -  _tick); //比买一低1，概率低
			if (_aggressiveFader)
			{
				_askP = isnan(_askP) ? NAN : min(_askP, max(maker.ask_price[0], _askP - _tick));
			}
		}
		else if (_net <= -_maxPos) {
			_askP = isnan(_askP)? NAN :max(_askP, maker.ask_price[0] +  _tick); //比卖一高1，概率低
			if (_aggressiveFader)
			{
				_bidP = isnan(_bidP) ? NAN : max(_bidP, min(maker.bid_price[0], _bidP + _tick));
			}
		}

        STRATEGY_ASYNC_MKV_LOG_START(_logger);
        STRATEGY_ASYNC_MKV_LOG_ADD("_theto", _theto);
        STRATEGY_ASYNC_MKV_LOG_ADD("_faderTick", _faderTick);
        STRATEGY_ASYNC_MKV_LOG_ADD("_pos_adjust_bid", _pos_adjust_bid);
        STRATEGY_ASYNC_MKV_LOG_ADD("_pos_adjust_ask", _pos_adjust_ask);
        STRATEGY_ASYNC_MKV_LOG_ADD("_edge", _edge);
        STRATEGY_ASYNC_MKV_LOG_ADD("_minEdge", _minEdge);
        STRATEGY_ASYNC_MKV_LOG_ADD("edge", edge);
        STRATEGY_ASYNC_MKV_LOG_ADD("_net", _net);
        STRATEGY_ASYNC_MKV_LOG_ADD("_maxPos", _maxPos);
        STRATEGY_ASYNC_MKV_LOG_ADD("_bidP", _bidP);
        STRATEGY_ASYNC_MKV_LOG_ADD("_askP", _askP);
		STRATEGY_ASYNC_MKV_LOG_ADD("_deltaProtect", _deltaProtect);
        STRATEGY_ASYNC_MKV_LOG_END("refer pricing2");
	}
	else
	{
		//_ewmaCount不够
		_bidP = NAN; //不能正常定价的话，就不能使用之前的值
		_askP = NAN; //不能正常定价的话，就不能使用之前的值
	}
}

void FutureMMStrategy::onFairMaker() {
	_lots = _pInstrument->lots[_level];
	double microPrice = (maker.bid_price[0] * maker.ask_volume[0] + maker.ask_price[0] * maker.bid_volume[0]) / (maker.bid_volume[0] + maker.ask_volume[0]);

	double midPrice = (maker.bid_price[0] + maker.ask_price[0]) / 2;
	
	double medianPrice = (maker.last_price > maker.bid_price[0] && maker.last_price < maker.ask_price[0]) ? maker.last_price : maker.last_price <= maker.bid_price[0] ? maker.bid_price[0] : maker.ask_price[0];

	if (_fair_refer_calculator == 0)
	{
		//microPrice
		_fair = microPrice;
	}
	else if (_fair_refer_calculator == 1)
	{
		//midPrice
		_fair = midPrice;
	}
	else if (_fair_refer_calculator == 3)
	{
		//medianPrice
		_fair = medianPrice;
	}
	else
	{
		//hybrid
		if (maker.ask_price[0] - maker.bid_price[0] > _tick)
		{
			//没有足够流动性,则midPrice
			_fair = midPrice;
		}
		else
		{
			//有流动性,则microPrice
			_fair = microPrice;
		}
	}
}

bool FutureMMStrategy::validTick(FutureMM::TransferedMarketData tick)
{
	//ReferPricing function
	if (_pInstrument->exchangeId == ExchangeId::GFEX) {
		if (maker.ask_price[0] - maker.bid_price[0] > 8 * _tick) //价差满足最大价差
		{
			return false;
		}
		else
		{
			return true;
		}
	}
    auto ask5 = getAsk5(tick, 2 * _lots, 10 * _tick);
    auto bid5 = getBid5(tick, 2 * _lots, 10 * _tick);
    if (isnan(ask5.price) || isnan(bid5.price))
    {
        return false;
    }
	if (ask5.price - bid5.price > 8 * _tick) //至少两家做市商在场
	{
		return false;
	}
	return true;
}

void FutureMMStrategy::doStrategyJobs()
{
	strategyMain();
}

void FutureMMStrategy::strategyMain()
{
	try
	{
        _eventTriggerTime = getNowTimeNs();
		processMarketDatas();
		Feed feed;
		while (_feedQueue.try_dequeue(feed))
		{
			std::visit([this](auto&& arg){processMessage(arg);}, feed);
		}

        processOtherPortfolioTrades();
		
		onTime();

		while (!makerEventLogicChain());
        while (!referEventLogicChain());
        if (_makerTradingStatus == MakerEventLogicChain::Quoting)
        {
            processQuoting();
        };

        updateObligationWithTradeStatus();
	}
	catch (std::exception const& e)
	{
		STRATEGY_ASYNC_LOG_ERROR(_logger, "Exception When Strategy Running=", e.what());
	}
	catch (char const* e)
	{
		STRATEGY_ASYNC_LOG_ERROR(_logger, "Exception When Strategy Running=", e);
	}
	catch (int e)
	{
		STRATEGY_ASYNC_LOG_ERROR(_logger, "Exception When Strategy Running=", e);
	}
	catch (...)
	{
		STRATEGY_ASYNC_LOG_ERROR(_logger, "Exception When Strategy Running= No Reason.");
	}
}

OpenClose FutureMMStrategy::getOpenClose(Instrument* pInstrument_, LongShort longShort_, int volume_)
{
	_hold = _pInstrument->hold;
	VolumeType hold = _hold;

	OpenClose ret;

	if (pInstrument_->exchangeId != ExchangeId::SHFE &&
	    pInstrument_->exchangeId != ExchangeId::INE &&
	    pInstrument_->exchangeId != ExchangeId::CFFEX)
	{
		switch (longShort_)
		{
            case LONG_:
                return (volume_ > pInstrument_->totalClosableShortPosition - hold) ? OPEN : CLOSE;
            case SHORT_:
                return (volume_ > pInstrument_->totalClosableLongPosition - hold) ? OPEN : CLOSE;
            default:
                ret = OPEN_CLOSE_UNINITIALIZED;
                break;
		}
	}
	else
	{
        switch (longShort_)
        {
            case LONG_:
                if (volume_ > pInstrument_->totalShortPosition - hold)
                    ret = OPEN;
                else if (volume_ <= pInstrument_->totalClosableShortPosition - pInstrument_->todayClosableShortPosition)
                    ret = CLOSE;
                else if (volume_ <= pInstrument_->todayClosableShortPosition)
                    ret = CLOSE_TODAY;
                else
                    ret = OPEN;
                break;
            case SHORT_:
                if (volume_ > pInstrument_->totalLongPosition - hold)
                    ret = OPEN;
                else if (volume_ <= pInstrument_->totalClosableLongPosition - pInstrument_->todayClosableLongPosition)
                    ret = CLOSE;
                else if (volume_ <= pInstrument_->todayClosableLongPosition)
                    ret = CLOSE_TODAY;
                else
                    ret = OPEN;
                break;
            default:
                ret = OPEN_CLOSE_UNINITIALIZED;
                break;
        }
    }

	return ret;
}

int FutureMMStrategy::getObligationTicks()
{
	int maxObligationTicks = _maxObligationTicks;
	if (_useQuote)
	{
		auto askQuoteResidualVolume = _pQuote ? max(_pQuote->askSide.volumeOriginalTotal - _pQuote->askSide.volumeTraded, 0) : 0;
		auto bidQuoteResidualVolume = _pQuote ? max(_pQuote->bidSide.volumeOriginalTotal - _pQuote->bidSide.volumeTraded, 0) : 0;
		if (getSimpleOrderStatus(_pQuote) == SimpleOrderStatus::ExchangeOrder
			&& askQuoteResidualVolume >= _lots
			&& bidQuoteResidualVolume >= _lots)
		{
			int ret = round((_pQuote->askSide.price - _pQuote->bidSide.price) / _tick);
			return ret <= maxObligationTicks ? ret : 0;
		}
	}
	else
	{
		if (getSimpleOrderStatus(_pBidOrder) == SimpleOrderStatus::ExchangeOrder
			&& getSimpleOrderStatus(_pAskOrder) == SimpleOrderStatus::ExchangeOrder)
		{
			auto bidResidualVolume = max(_pBidOrder->volumeOriginalTotal - _pBidOrder->volumeTraded, 0);
			auto askResidualVolume = max(_pAskOrder->volumeOriginalTotal - _pAskOrder->volumeTraded, 0);
			if(bidResidualVolume >= _lots
				&& askResidualVolume >= _lots)
			{
				int ret = round((_pAskOrder->price - _pBidOrder->price) / _tick);
				return ret <= maxObligationTicks ? ret : 0;
			}
		}
	}
	return 0;
}

void FutureMMStrategy::updateObligationWithTradeStatus()
{
    auto nowTime = getNowTimeNs();

    if (nowTime - _lastUpdateObligationWithTradeStatusTime > 1000000000)
    {
        if (_useQuote)
        {
            if (NULL != _pQuote && NULL != _pQuote->pInstrument)
            {
                if (InstrumentTradingStatus::Trading != _pQuote->pInstrument->tradingStatus)
                {
                    _obligationStartTime = steady_clock::now();
                    if (_isTradingStatus)
                    {
                        // 当tradingStatus从交易状态进入非交易状态时，更新义务统计
                        updateObligation();
                    }
                    _isTradingStatus = false;
                }
                else
                {
                    _isTradingStatus = true;
                }
            }
        }
        else
        {
            if (NULL != _pBidOrder && NULL != _pBidOrder->pInstrument)
            {
                if (InstrumentTradingStatus::Trading != _pBidOrder->pInstrument->tradingStatus)
                {
                    _obligationStartTime = steady_clock::now();
                    if (_isTradingStatus)
                    {
                        // 当tradingStatus从交易状态进入非交易状态时，更新义务统计
                        updateObligation();
                    }
                    _isTradingStatus = false;
                }
                else
                {
                    _isTradingStatus = true;
                }
            }
            else if (NULL != _pAskOrder && NULL != _pAskOrder->pInstrument)
            {
                if (InstrumentTradingStatus::Trading != _pAskOrder->pInstrument->tradingStatus)
                {
                    _obligationStartTime = steady_clock::now();
                    if (_isTradingStatus)
                    {
                        // 当tradingStatus从交易状态进入非交易状态时，更新义务统计
                        updateObligation();
                    }
                    _isTradingStatus = false;
                }
                else
                {
                    _isTradingStatus = true;
                }
            }
        }
        _lastUpdateObligationWithTradeStatusTime = nowTime;
    }
}

void FutureMMStrategy::updateObligation()
{
	int maxObligationTicks = _maxObligationTicks;
	bool useObligationStat = _useObligationStat;

	if (useObligationStat)
	{
		if (auto obligationTicks = getObligationTicks();
			obligationTicks != _obligationTicks)
		{
			auto nowTime = steady_clock::now();
			auto obligationPeriod = duration_cast<milliseconds>(nowTime - _obligationStartTime).count();
			if (_obligationTicks < _maxStatTicks)
			{
				_obligationArray[_obligationTicks] += obligationPeriod;

				double P = 0.;
				double totalRn = 0;

                STRATEGY_ASYNC_MKV_LOG_START(_logger);
				//stringstream ss;
				for (int n = 0; n < _maxStatTicks; ++n)
				{
					auto Rn = _obligationArray[n];
					//ss << Rn << ",";
                    STRATEGY_ASYNC_MKV_LOG_ADD("Rn", Rn);
					totalRn += Rn;
					if (n != 0)
					{
						P += Rn * (15 - pow(1.6, n));
					}
				}
				P /= totalRn;
                STRATEGY_ASYNC_MKV_LOG_ADD("P", P);
                STRATEGY_ASYNC_MKV_LOG_END("updateObligation");
			}

			if (0 < _obligationTicks && _obligationTicks <= maxObligationTicks)
			{
				_pInstrument->obligationFullfilCount += obligationPeriod;
			}

			_obligationTicks = obligationTicks;
			_obligationStartTime = nowTime;
		}
	}
}

PriceType FutureMMStrategy::getJoinAsk(FutureMM::TransferedMarketData md_, int joinVolume_)
{
	VolumeType vol = 0;
	int i = 0;
	while ( i < 5) {
		vol += md_.ask_volume[i];
		if (vol >= joinVolume_) {
			break;
		}
		i++;
	}
	return md_.ask_price[i];
}

PriceType FutureMMStrategy::getJoinBid(FutureMM::TransferedMarketData md_, int joinVolume_)
{
	VolumeType vol = 0;
	int i = 0;
	while (i < 5)
	{
		vol += md_.bid_volume[i];
		if (vol >= joinVolume_) {
			break;
		}
		i++;
	}
	return md_.bid_price[i];
}

void FutureMMStrategy::SVMProcess()
{
	int SVMJoinVolume = _SVMJoinVolume;
	double offset_bid, offset_ask;
	double TRADEDPRICE_AVG_ASK1 = 0, TRADEDPRICE_AVG_BID1 = 0;
	VolumeType VOL;
	if (_rCount > 1)
	{
		auto level2_bid = getJoinBid(maker, SVMJoinVolume);
		auto BID1PRICE = refer.bid_price[0];
		offset_bid = _bidMACD.update(level2_bid - BID1PRICE);

		auto level2_ask = getJoinAsk(maker, SVMJoinVolume);
		auto ASK1PRICE = refer.ask_price[0];
		offset_ask = _askMACD.update(level2_ask - ASK1PRICE);
	}
	if (_rCount > 2)
	{
		VOL = refer.volume - lastRefer.tick.volume;
		if (VOL)
		{
			auto VALUE = refer.turnover - lastRefer.tick.turnover;
			auto TRADEDPRICE_AVG = VALUE / VOL / _mu;
			TRADEDPRICE_AVG_ASK1 = VOL > 0 ? TRADEDPRICE_AVG - lastRefer.tick.ask_price[0] : 0;
			TRADEDPRICE_AVG_BID1 = VOL > 0 ? TRADEDPRICE_AVG - lastRefer.tick.bid_price[0] : 0;
		}

		auto BID1VOLUME = refer.bid_volume[0];
		auto ASK1VOLUME = refer.ask_volume[0];

		auto ask1BackwardTick = (refer.ask_price[0] - lastRefer.tick.ask_price[0]);
		auto bid1BackwardTick = (refer.bid_price[0] - lastRefer.tick.bid_price[0]);

		_bidFeatures << VOL, TRADEDPRICE_AVG_BID1, ASK1VOLUME, bid1BackwardTick, offset_bid;
		auto bidSignal = _bidPredictor.predict(_bidFeatures);

		_askFeatures << VOL, TRADEDPRICE_AVG_ASK1, BID1VOLUME, ask1BackwardTick, offset_ask;
		auto askSignal = _askPredictor.predict(_askFeatures);

		int newSVMSignal = 0;
		if (bidSignal && !askSignal)
		{
			newSVMSignal = -1;
		}
		else if (!bidSignal && askSignal)
		{
			newSVMSignal = 1;
		}
		if (newSVMSignal != _SVMSignal)
		{
			_isSVMSignalChanging = true;
			_SVMSignal = newSVMSignal;
		}
		STRATEGY_LOG_INFO(_logger, "SVM: SVMSignal=" << _SVMSignal << ", isSVMSignalChanging=" << _isSVMSignalChanging);
		STRATEGY_LOG_INFO(_logger, "SVM: bidSignal=" << bidSignal << ", VOL=" << VOL << ", TRADEDPRICE_AVG_BID1=" << TRADEDPRICE_AVG_BID1 << ", ASK1VOLUME=" << ASK1VOLUME << ", bid1BackwardTick=" << bid1BackwardTick << ", offset_bid=" << offset_bid);
		STRATEGY_LOG_INFO(_logger, "SVM: askSignal=" << askSignal << ", VOL=" << VOL << ", TRADEDPRICE_AVG_ASK1=" << TRADEDPRICE_AVG_ASK1 << ", BID1VOLUME=" << BID1VOLUME << ", ask1BackwardTick=" << ask1BackwardTick << ", offset_ask=" << offset_ask);
	}
}

void FutureMMStrategy::sendAlarmMessage(std::string const& str) {
	STRATEGY_ASYNC_LOG_INFO(_logger, "sendAlarmMessage", str);
	AbnormalInfo abonomalMessage;
	abonomalMessage.instrumentId = _pInstrument->instrumentId;
	abonomalMessage.time = getNowTimeNs();
	abonomalMessage.level = -1;
	abonomalMessage.abnormalInfo = str;
	InstrumentManager::getInstance().sendAbnormalInfo(abonomalMessage);
	return;
}

#include "VolatilityHis.h"
#include "OptionPricingUtilities.h"
#include "Functions.h"
#include "MessageService.h"
#include "PortfolioDataModel.h"
#include "RiskSourceModel.h"

#include <string>
#include <QLabel>
#include <QHBoxLayout>

using namespace::std;

const QMap<MarketDataHisType, QString> VolatilityHis::typeText
{
	{ MarketDataHisType::VOLATILITY, "Vol" },
	{ MarketDataHisType::BASE_OFFSET, "Base offset" },
	{ MarketDataHisType::PNL, "P&L" },
	{ MarketDataHisType::DELTA, "Delta" },
	{ MarketDataHisType::VEGA, "Vega" },
	{ MarketDataHisType::GAMMA, "Gamma" },
};

VolatilityHis::VolatilityHis(QWidget *parent)
    : FramelessDialog(parent)
{
	ui.setupUi(this);

	_rescaleButton = new QPushButton("Rescale", this);

	createTypeComboBox();
	createRiskClassComboBox();
	createPortfolioComboBox();
	createExchangeComboBox();
	createUnderlyingComboBox();
	createExpiryComboBox();
	createStrikeComboBox();
	createCallPutComboBox();

	_riskClassComboBox->setHidden(true);
	_portfolioComboBox->setHidden(true);
	_exchangeComboBox->setHidden(false);
	_underlyingComboBox->setHidden(false);
	_expiryComboBox->setHidden(false);
	_strikeComboBox->setHidden(false);
	_callPutComboBox->setHidden(true);

	auto currentStrikeText = _strikeComboBox->itemText(0);
	_strikeComboBox->setCurrentIndex(0);
	emit _strikeComboBox->currentTextChanged(currentStrikeText);

	createLayout();
}

void VolatilityHis::createRiskClassComboBox()
{
	_riskClassComboBox = new QComboBox(this);
	for (int i = 0; i < static_cast<int>(RiskDataNew::Type::UNKNOWN); ++i)
	{
		_riskClassComboBox->insertItem(i, RiskDataNew::typeText[static_cast<RiskDataNew::Type>(i)]);
	}
	_riskClassComboBox->setEditable(false);
	connect(_riskClassComboBox, &QComboBox::currentTextChanged, this, &VolatilityHis::onRiskClassChange);
}

void VolatilityHis::createPortfolioComboBox()
{
	auto portfolios = PortfolioDataModel::getInstance().data();
	_portfolioComboBox = new QComboBox(this);
	for (auto portfolio : portfolios)
	{
		_portfolioComboBox->insertItem(portfolio.portfolioId, portfolio.portfolioName);
	}
	_portfolioComboBox->setEditable(false);
	connect(_portfolioComboBox, &QComboBox::currentTextChanged, this, &VolatilityHis::onExchangeChange);
}

void VolatilityHis::createExchangeComboBox()
{
	auto exchanges = InstrumentDataModel::getInstance().getExchanges();
	_exchangeComboBox = new QComboBox(this);
	for (auto exchange : exchanges)
	{
		_exchangeComboBox->addItem(ExchangeIdText[exchange]);
	}
	//_exchangeComboBox->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
	_exchangeComboBox->setEditable(false);
	connect(_exchangeComboBox, &QComboBox::currentTextChanged, this, &VolatilityHis::onExchangeChange);
}

void VolatilityHis::createUnderlyingComboBox()
{
	ExchangeId exchangeId = ExchangeIdText.key(_exchangeComboBox->currentText());
	auto underlyings = InstrumentDataModel::getInstance().getUnderlyingsForExchange(exchangeId);
	_underlyingComboBox = new QComboBox(this);
	_underlyingComboBox->addItems(underlyings);
	//_underlyingComboBox->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
	_underlyingComboBox->setEditable(false);
	connect(_underlyingComboBox, &QComboBox::currentTextChanged, this, &VolatilityHis::onUnderlyingChange);
}

void VolatilityHis::createExpiryComboBox()
{
	ExchangeId exchangeId = ExchangeIdText.key(_exchangeComboBox->currentText());
	auto expirys = InstrumentDataModel::getInstance().getExpiryDateForUnderlying(exchangeId, _underlyingComboBox->currentText());
	_expiryComboBox = new QComboBox(this);
	for (auto expriy : expirys)
	{
		_expiryComboBox->addItem(expriy.toString("yyyy-MM-dd"));
	}
	
	//_expiryComboBox->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
	_expiryComboBox->setEditable(false);
	connect(_expiryComboBox, &QComboBox::currentTextChanged, this, &VolatilityHis::onExpiryChange);
}

void VolatilityHis::createStrikeComboBox()
{
	ExchangeId exchangeId = ExchangeIdText.key(_exchangeComboBox->currentText());
	auto pPairInstruments = InstrumentDataModel::getInstance().getInstrumentForExpiry(exchangeId, _underlyingComboBox->currentText(), QDate::fromString(_expiryComboBox->currentText(), "yyyy-MM-dd"));
	_strikeComboBox = new QComboBox(this);
	_strikeMap.clear();
	for (auto pPairInstrument : pPairInstruments)
	{
		double strike = OptionPricingUtilities::getX(*pPairInstrument.first);
		if (pPairInstrument.first->pBaseInstrument.lock())
		{
			_strikeMap[QString::number(strike, 'f', pPairInstrument.first->pBaseInstrument.lock()->numOfDigits)] = strike;
		}
		else
		{
			_strikeMap[QString::number(strike, 'f', pPairInstrument.first->numOfDigits)] = strike;
		}
	}
	_strikeComboBox->insertItems(0, _strikeMap.keys());

	//_strikeComboBox->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
	_strikeComboBox->setEditable(false);
	connect(_strikeComboBox, &QComboBox::currentTextChanged, this, &VolatilityHis::onStrikeChange);
}

void VolatilityHis::createCallPutComboBox()
{
	_callPutComboBox = new QComboBox(this);
	for (int i = 0; i < static_cast<int>(CallPut::NOT_APPLICABLE); ++i)
	{
		_callPutComboBox->insertItem(i, CallPutText[static_cast<CallPut>(i)]);
	}
	_callPutComboBox->setEditable(false);
	connect(_callPutComboBox, &QComboBox::currentTextChanged, this, &VolatilityHis::onCallPutChange);
}

void VolatilityHis::createTypeComboBox()
{
	_typeComboBox = new QComboBox(this);
	for (int i = 0; i < static_cast<int>(MarketDataHisType::Count); ++i)
	{
		_typeComboBox->insertItem(i, typeText[static_cast<MarketDataHisType>(i)]);
	}
	_typeComboBox->setEditable(false);
	connect(_typeComboBox, &QComboBox::currentTextChanged, this, &VolatilityHis::onTypeChange);
}

void VolatilityHis::createPlotsGroupBox()
{
	if (_modelPlot != nullptr)
	{
		delete _modelPlot;
	}

	auto type = typeText.key(_typeComboBox->currentText());
	auto exchange = ExchangeIdText.key(_exchangeComboBox->currentText());
	if (type == MarketDataHisType::VOLATILITY)
	{
		_modelPlot = new VolatilityHisModelPlot(type, exchange, _underlyingComboBox->currentText(), _expiryComboBox->currentText(), _strikeMap[_strikeComboBox->currentText()]);
	}
	else if (type == MarketDataHisType::BASE_OFFSET)
	{
		_modelPlot = new VolatilityHisModelPlot(type, exchange, _underlyingComboBox->currentText(), _expiryComboBox->currentText());
	}
	else if (type == MarketDataHisType::PNL
		|| type == MarketDataHisType::DELTA
		|| type == MarketDataHisType::VEGA
		|| type == MarketDataHisType::GAMMA)
	{
		auto riskType = RiskDataNew::typeText.key(_riskClassComboBox->currentText());
		auto portfolioId = PortfolioDataModel::getInstance().getPortfolioIdByName(_portfolioComboBox->currentText());
		if (riskType == RiskDataNew::Type::PORTFOLIO)
		{
			_modelPlot = new VolatilityHisModelPlot(type, riskType, portfolioId);
		}
		else if (riskType == RiskDataNew::Type::EXCHANGE)
		{
			_modelPlot = new VolatilityHisModelPlot(type, riskType, portfolioId, exchange);
		}
		else if (riskType == RiskDataNew::Type::UNDERLYING)
		{
			_modelPlot = new VolatilityHisModelPlot(type, riskType, portfolioId, exchange, _underlyingComboBox->currentText());
		}
		else if (riskType == RiskDataNew::Type::EXPIRY)
		{
			_modelPlot = new VolatilityHisModelPlot(type, riskType, portfolioId, exchange, _underlyingComboBox->currentText(), _expiryComboBox->currentText());
		}
		else if (riskType == RiskDataNew::Type::INSTRUMENT)
		{
			auto callPut = CallPutText.key(_callPutComboBox->currentText());
			_modelPlot = new VolatilityHisModelPlot(type, riskType, portfolioId, exchange, _underlyingComboBox->currentText(), _expiryComboBox->currentText(), _strikeMap[_strikeComboBox->currentText()], callPut);
		}
	}
	connect(&InstrumentDataModel::getInstance(), &InstrumentDataModel::timerVolatilityUpdated, _modelPlot, &VolatilityHisModelPlot::onUpdate);
	connect(_rescaleButton, &QPushButton::clicked, _modelPlot, &VolatilityHisModelPlot::onRescale);

	auto oldGroupBox = _curveGroupBox; 
	_curveGroupBox = new QGroupBox();
	_curveGroupBox->setMinimumHeight(100);
	auto layout = new QHBoxLayout();
	layout->addWidget(_modelPlot);

	_curveGroupBox->setLayout(layout);
	if (oldGroupBox != nullptr && _mainLayout != nullptr)
	{
		_mainLayout->replaceWidget(oldGroupBox, _curveGroupBox);
	}
	if (oldGroupBox != nullptr)
	{
		delete oldGroupBox;
		oldGroupBox = nullptr;
	}
}

void VolatilityHis::createLayout()
{
	auto topLayout = new QHBoxLayout();
	topLayout->addWidget(_typeComboBox);
	topLayout->addWidget(_riskClassComboBox);
	topLayout->addWidget(_portfolioComboBox);
	topLayout->addWidget(_exchangeComboBox);
	topLayout->addWidget(_underlyingComboBox);
	topLayout->addWidget(_expiryComboBox);
	topLayout->addWidget(_callPutComboBox);
	topLayout->addWidget(_strikeComboBox);
	topLayout->addStretch();
	topLayout->addWidget(_rescaleButton);

	_mainLayout = new QVBoxLayout();
	_mainLayout->addLayout(topLayout, 0);
	_mainLayout->addWidget(_curveGroupBox, 1);
	setLayout(_mainLayout);
}

void VolatilityHis::onTypeChange(const QString& type_)
{
	auto type = typeText.key(_typeComboBox->currentText());
	if (type == MarketDataHisType::VOLATILITY)
	{
		_riskClassComboBox->setHidden(true);
		_portfolioComboBox->setHidden(true);
		_exchangeComboBox->setHidden(false);
		_underlyingComboBox->setHidden(false);
		_expiryComboBox->setHidden(false);
		_strikeComboBox->setHidden(false);
		_callPutComboBox->setHidden(true);
	}
	else if (type == MarketDataHisType::BASE_OFFSET)
	{
		_riskClassComboBox->setHidden(true);
		_portfolioComboBox->setHidden(true);
		_exchangeComboBox->setHidden(false);
		_underlyingComboBox->setHidden(false);
		_expiryComboBox->setHidden(false);
		_strikeComboBox->setHidden(true);
		_callPutComboBox->setHidden(true);
	}
	else if (type == MarketDataHisType::PNL
		|| type == MarketDataHisType::DELTA
		|| type == MarketDataHisType::VEGA
		|| type == MarketDataHisType::GAMMA)
	{
		_riskClassComboBox->setHidden(false);
		_portfolioComboBox->setHidden(false);
		_exchangeComboBox->setHidden(true);
		_underlyingComboBox->setHidden(true);
		_expiryComboBox->setHidden(true);
		_strikeComboBox->setHidden(true);
		_callPutComboBox->setHidden(true);

		_riskClassComboBox->setCurrentIndex(static_cast<int>(RiskDataNew::Type::PORTFOLIO));
	}
	createPlotsGroupBox();
}

void VolatilityHis::onRiskClassChange(const QString& riskClass_)
{
	auto riskType = RiskDataNew::typeText.key(riskClass_);
	if (riskType == RiskDataNew::Type::PORTFOLIO)
	{
		_portfolioComboBox->setHidden(false);
		_exchangeComboBox->setHidden(true);
		_underlyingComboBox->setHidden(true);
		_expiryComboBox->setHidden(true);
		_strikeComboBox->setHidden(true);
		_callPutComboBox->setHidden(true);
	}
	else if (riskType == RiskDataNew::Type::EXCHANGE)
	{
		_portfolioComboBox->setHidden(false);
		_exchangeComboBox->setHidden(false);
		_underlyingComboBox->setHidden(true);
		_expiryComboBox->setHidden(true);
		_strikeComboBox->setHidden(true);
		_callPutComboBox->setHidden(true);
	}
	else if (riskType == RiskDataNew::Type::UNDERLYING)
	{
		_portfolioComboBox->setHidden(false);
		_exchangeComboBox->setHidden(false);
		_underlyingComboBox->setHidden(false);
		_expiryComboBox->setHidden(true);
		_strikeComboBox->setHidden(true);
		_callPutComboBox->setHidden(true);
	}
	else if (riskType == RiskDataNew::Type::EXPIRY)
	{
		_portfolioComboBox->setHidden(false);
		_exchangeComboBox->setHidden(false);
		_underlyingComboBox->setHidden(false);
		_expiryComboBox->setHidden(false);
		_strikeComboBox->setHidden(true);
		_callPutComboBox->setHidden(true);
	}
	else if (riskType == RiskDataNew::Type::INSTRUMENT)
	{
		_portfolioComboBox->setHidden(false);
		_exchangeComboBox->setHidden(false);
		_underlyingComboBox->setHidden(false);
		_expiryComboBox->setHidden(false);
		_strikeComboBox->setHidden(false);
		_callPutComboBox->setHidden(false);
	}
	createPlotsGroupBox();
}

void VolatilityHis::onPortfolioChange(const QString& portfolio_)
{
	createPlotsGroupBox();
}

void VolatilityHis::onExchangeChange(const QString& exchange_)
{
	ExchangeId exchangeId = ExchangeIdText.key(exchange_);
	auto underlyings = InstrumentDataModel::getInstance().getUnderlyingsForExchange(exchangeId);
	_underlyingComboBox->clear();
	_underlyingComboBox->addItems(underlyings);
}

void VolatilityHis::onUnderlyingChange(const QString& underlying_)
{
	ExchangeId exchangeId = ExchangeIdText.key(_exchangeComboBox->currentText());
	auto expiryDates = InstrumentDataModel::getInstance().getExpiryDateForUnderlying(exchangeId, underlying_);
	_expiryComboBox->clear();
	for (auto expriy : expiryDates)
	{
		_expiryComboBox->addItem(expriy.toString("yyyy-MM-dd"));
	}
}

void VolatilityHis::onExpiryChange(const QString& expiry_)
{
	ExchangeId exchangeId = ExchangeIdText.key(_exchangeComboBox->currentText());
	auto pPairInstruments = InstrumentDataModel::getInstance().getInstrumentForExpiry(exchangeId, _underlyingComboBox->currentText(), QDate::fromString(_expiryComboBox->currentText(), "yyyy-MM-dd"));
	_strikeComboBox->clear();
	_strikeMap.clear();
	for (auto pPairInstrument : pPairInstruments)
	{
		double strike = OptionPricingUtilities::getX(*pPairInstrument.first);
		if (pPairInstrument.first->pBaseInstrument.lock())
		{
			_strikeMap[QString::number(strike, 'f', pPairInstrument.first->pBaseInstrument.lock()->numOfDigits)] = strike;
		}
		else
		{
			_strikeMap[QString::number(strike, 'f', pPairInstrument.first->numOfDigits)] = strike;
		}
	}
	_strikeComboBox->insertItems(0, _strikeMap.keys());
}

void VolatilityHis::onStrikeChange(const QString& strike_)
{
	createPlotsGroupBox();
}

void VolatilityHis::onCallPutChange(const QString& callPut_)
{
	createPlotsGroupBox();
}
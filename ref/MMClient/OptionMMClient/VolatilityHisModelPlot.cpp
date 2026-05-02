#include "VolatilityHisModelPlot.h"
#include "VolatilityHis.h"
#include "OptionPricingUtilities.h"

#include <QEvent>
#include <QMouseEvent>
#include <QWT/qwt_plot_panner.h>
#include <QWT/qwt_legend.h>

VolatilityHisModelPlot::VolatilityHisModelPlot(MarketDataHisType type_, ExchangeId exchange_, QString underlying_, QString expiryString_, double strike_, QWidget* parent)
	: QwtPlot(parent), _type(type_), _exchange(exchange_), _underlying(underlying_), _expiry(expiryString_), _strike(strike_)
{
	initialize();
}

VolatilityHisModelPlot::VolatilityHisModelPlot(MarketDataHisType type_, RiskDataNew::Type riskType_, int portfolioId_, ExchangeId exchange_, QString underlying_, QString expiryString_, double strike_, CallPut callPut_, QWidget* parent)
	: QwtPlot(parent), _type(type_), _riskType(riskType_), _portfolioId(portfolioId_), _exchange(exchange_), _underlying(underlying_), _expiry(expiryString_), _strike(strike_), _callPut(callPut_)
{
	initialize();
}

void VolatilityHisModelPlot::initialize()
{
	canvas()->setStyleSheet("border: 1px solid Gray;background-color: rgb(242, 236, 225);");

	setGrid();

	if (_type == MarketDataHisType::PNL)
	{
		initializePnlCurves();
	}
	else
	{
		initializeSingleCurve();
	}

	QwtPlotMagnifier *zoom = new QwtPlotMagnifier(canvas());
	zoom->setAxisEnabled(Axis::yLeft, false);
	QwtPlotPanner *panner = new QwtPlotPanner(canvas());

	setAxisAutoScale(QwtPlot::xBottom, true);
	setAxisAutoScale(QwtPlot::yLeft, true);
	setAxisTitle(QwtPlot::xBottom, "Time");
	if (_type == MarketDataHisType::VOLATILITY)
	{
		setAxisTitle(QwtPlot::yLeft, "TheoreticalVolatility");
	}
	else if (_type == MarketDataHisType::BASE_OFFSET)
	{
		setAxisTitle(QwtPlot::yLeft, "Market Implied Base Offset");
	}
	else if (_type == MarketDataHisType::PNL)
	{
		setAxisTitle(QwtPlot::yLeft, "P&L");
	}
	else if (_type == MarketDataHisType::DELTA)
	{
		setAxisTitle(QwtPlot::yLeft, "Delta");
	}
	else if (_type == MarketDataHisType::VEGA)
	{
		setAxisTitle(QwtPlot::yLeft, "Vega");
	}
	else if (_type == MarketDataHisType::GAMMA)
	{
		setAxisTitle(QwtPlot::yLeft, "Gamma");
	}

	QTime basetime;
	if (_exchange == ExchangeId::SSE || _exchange == ExchangeId::SZSE || _exchange == ExchangeId::CFFEX)
	{
		setAxisScaleDraw(QwtPlot::xBottom, new StockTimeScaleDraw());	//设置x轴的刻度绘画  
	}
	else
	{
		setAxisScaleDraw(QwtPlot::xBottom, new FuturesTimeScaleDraw());	//设置x轴的刻度绘画  
	}

	setAxisLabelAlignment(QwtPlot::xBottom, Qt::AlignBottom);

	onUpdate();
}

void VolatilityHisModelPlot::setGrid()
{
	grid = new QwtPlotGrid;
	grid->enableXMin(true);
	grid->enableYMin(true);
	grid->enableX(true);
	grid->enableY(true);
	grid->setMajorPen(Qt::gray, 0, Qt::SolidLine);
	grid->setMinorPen(Qt::gray, 0, Qt::DotLine);
	grid->attach(this);
}

void VolatilityHisModelPlot::initializeSingleCurve()
{
	hisLine = new QwtPlotCurve("Lines");
	hisLine->setPen(QColor(61, 179, 77), 2);
	hisLine->attach(this);
}

void VolatilityHisModelPlot::initializePnlCurves()
{
	//hisLine = new QwtPlotCurve("总P&L");
	//hisLine->setPen(QColor(61, 179, 77), 2);
	//hisLine->attach(this);

	hisLine2 = new QwtPlotCurve("持仓P&L");
	hisLine2->setPen(QColor(Qt::blue), 2);
	hisLine2->attach(this);

	hisLine3 = new QwtPlotCurve("交易P&L");
	hisLine3->setPen(QColor(Qt::green), 2);
	hisLine3->attach(this);

	auto legend = new QwtLegend();
	insertLegend(legend, QwtPlot::BottomLegend);
}

void VolatilityHisModelPlot::onUpdate()
{
	if (_type == MarketDataHisType::VOLATILITY)
	{
		auto wingCurveSeries = InstrumentDataModel::getInstance().volatilitySnapShot(_exchange, _underlying, _expiry, _strike);
		if (wingCurveSeries.empty())
		{
			return;
		}
		hisLine->setSamples(wingCurveSeries);
	}
	else if (_type == MarketDataHisType::BASE_OFFSET)
	{
		auto wingCurveSeries = InstrumentDataModel::getInstance().baseOffsetSnapShot(_exchange, _underlying, _expiry);
		if (wingCurveSeries.empty())
		{
			return;
		}
		hisLine->setSamples(wingCurveSeries);
	}
	else if (_type == MarketDataHisType::PNL)
	{
		/*auto theoreticalTradingPnLSeries = RiskSourceModel::getInstance().theoreticalTradingPnLSnapShot(_riskType, _portfolioId, _exchange, _underlying, _expiry, _strike, _callPut);*/
		auto theoreticalPreResetPositionPnLSeries = RiskSourceModel::getInstance().theoreticalPreResetPositionPnLSnapShot(_riskType, _portfolioId, _exchange, _underlying, _expiry, _strike, _callPut);
		auto theoreticalProResetTradingPnLSeries = RiskSourceModel::getInstance().theoreticalProResetTradingPnLSnapShot(_riskType, _portfolioId, _exchange, _underlying, _expiry, _strike, _callPut);

		if(/*theoreticalTradingPnLSeries.empty() || */theoreticalPreResetPositionPnLSeries.empty() || theoreticalProResetTradingPnLSeries.empty())
		{
			return;
		}
		//hisLine->setSamples(theoreticalTradingPnLSeries);
		hisLine2->setSamples(theoreticalPreResetPositionPnLSeries);
		hisLine3->setSamples(theoreticalProResetTradingPnLSeries);
	}
	else if (_type == MarketDataHisType::DELTA)
	{
		auto wingCurveSeries = RiskSourceModel::getInstance().deltaSnapShot(_riskType, _portfolioId, _exchange, _underlying, _expiry, _strike, _callPut);
		if (wingCurveSeries.empty())
		{
			return;
		}
		hisLine->setSamples(wingCurveSeries);
	}
	else if (_type == MarketDataHisType::VEGA)
	{
		auto wingCurveSeries = RiskSourceModel::getInstance().vegaSnapShot(_riskType, _portfolioId, _exchange, _underlying, _expiry, _strike, _callPut);
		if (wingCurveSeries.empty())
		{
			return;
		}
		hisLine->setSamples(wingCurveSeries);
	}
	else if (_type == MarketDataHisType::GAMMA)
	{
		auto wingCurveSeries = RiskSourceModel::getInstance().gammaSnapShot(_riskType, _portfolioId, _exchange, _underlying, _expiry, _strike, _callPut);
		if (wingCurveSeries.empty())
		{
			return;
		}
		hisLine->setSamples(wingCurveSeries);
	}
	replot();
}

void VolatilityHisModelPlot::onRescale()
{
	setAxisAutoScale(QwtPlot::xBottom, true);
	setAxisAutoScale(QwtPlot::yLeft, true);
	replot();
}

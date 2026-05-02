#pragma once

#include "RiskSourceModel.h"

#include <QPair>
#include <QTime>
#include <QWT\qwt_counter.h>
#include <QWT\qwt_plot.h>
#include <QWT\qwt_plot_canvas.h>
#include <QWT\qwt_plot_curve.h>
#include <QWT\qwt_plot_directpainter.h>
#include <QWT\qwt_plot_grid.h>
#include <QWT\qwt_plot_magnifier.h>
#include <QWT\qwt_plot_marker.h>
#include <QWT\qwt_plot_picker.h>
#include <QWT\qwt_picker_machine.h>
#include <QWT\qwt_symbol.h>
#include <QWT\qwt_text.h>
#include <QWT\qwt_scale_draw.h>  

enum class MarketDataHisType
{
	VOLATILITY,
	BASE_OFFSET,
	
	PNL,
	DELTA,
	VEGA,
	GAMMA,

	Count
};

// 股票及相关标的时间刻度表  
class StockTimeScaleDraw : public QwtScaleDraw
{
public:
	StockTimeScaleDraw(){}
	virtual QwtText label(double time) const
	{
		double actualTime = time;
		double amSecs = QTime(9, 30).secsTo(QTime(11, 30));
		if (time > amSecs)
		{
			actualTime += QTime(11, 30).secsTo(QTime(13, 0));
		}

		if (0 == ((int)(actualTime + 0.1)) % 60)
		{
			QTime upTime = baseTime.addSecs(static_cast<int>(actualTime));
			return upTime.toString("hh:mm:ss");
		}

		return "";
	}
private:
	QTime baseTime = QTime(9, 30);
};

// 期货及相关标的时间刻度表  
class FuturesTimeScaleDraw : public QwtScaleDraw
{
public:
	FuturesTimeScaleDraw() {}
	virtual QwtText label(double time) const
	{
		double actualTime = time;
		double am1Secs = QTime(9, 0).secsTo(QTime(10, 15));
		double am2Secs = am1Secs + QTime(10, 30).secsTo(QTime(11, 30));
		double pmSecs = am2Secs + QTime(13, 30).secsTo(QTime(15, 0));
		double midnightSecs = pmSecs + QTime(21, 0).secsTo(QTime(24, 0));
		if (time > am1Secs)
		{
			actualTime += QTime(10, 15).secsTo(QTime(10, 30));
		}
		if (time > am2Secs)
		{
			actualTime += QTime(11, 30).secsTo(QTime(13, 30));
		}
		if (time > pmSecs)
		{
			actualTime += QTime(15, 0).secsTo(QTime(21, 0));
		}

		if (0 == ((int)(actualTime + 0.1)) % 60)
		{
			QTime upTime = baseTime.addSecs(static_cast<int>(actualTime));
			return upTime.toString("hh:mm:ss");
		}

		return "";
	}
private:
	QTime baseTime = QTime(9, 0);
};

class VolatilityHisModelPlot : public QwtPlot
{
	Q_OBJECT
public:
	//baseoffset, volatility
	VolatilityHisModelPlot(MarketDataHisType type_, ExchangeId exchange_, QString underlying_, QString expiryString_, double strike_ = 0.0, QWidget* parent = nullptr);
	//pnl, delta, vega, gamma
	VolatilityHisModelPlot(MarketDataHisType type_, RiskDataNew::Type riskType_, int portfolioId_, ExchangeId exchange_ = ExchangeId::EXCHANGE_UNINITIALIZED, QString underlying_ = "", QString expiryString_ = "", double strike_ = 0.0, CallPut callPut_ = CallPut::UNINITIALIZED, QWidget* parent = nullptr);

	void initialize();
	void initializeSingleCurve();
	void initializePnlCurves();
	void setGrid();

public slots:
	void onUpdate();
	void onRescale();

private:
	QwtPlotCurve* curve = nullptr;
	QwtPlotGrid *grid;
	QwtPlotCurve *hisLine;
	QwtPlotCurve *hisLine2;
	QwtPlotCurve *hisLine3;

	MarketDataHisType _type;
	RiskDataNew::Type _riskType;
	int _portfolioId;
	ExchangeId _exchange;
	QString _underlying;
	QString _expiry;
	double _strike;
	CallPut _callPut;
};
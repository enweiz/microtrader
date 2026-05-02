#include <QTimer>
#include <QEvent>
#include <QMenu>
#include <QKeyEvent>
#include <QSizePolicy>
#include "VolatilityCurvePlot.h"
#include "InstrumentDataModel.h"
#include "OptionPricingUtilities.h"
#include "TradingPageFormMiniManager.h"
#include "QWT/qwt_scale_engine.h"
#include "QWT/qwt_scale_widget.h"
#include "QWT/qwt_text_label.h"
#include "QWT/qwt_plot_layout.h"
#include "VolatilityRiskPlot.h"
#include "RiskSourceModel.h"


//  同步左侧纵轴边界[2/28/2020 liujl5]
void updateMargins(QwtPlot* qwtPlot1,QwtPlot* qwtPlot2)
{
	int left1 = qwtPlot1->axisWidget(QwtPlot::yLeft)->geometry().width();//qwtPlot1->plotLayout()->scaleRect(QwtPlot::yLeft).width();
	int left2 = qwtPlot2->axisWidget(QwtPlot::yLeft)->geometry().width();//qwtPlot2->plotLayout()->scaleRect(QwtPlot::yLeft).width();
	qreal max = qMax(left1, left2);
	if (qwtPlot1->contentsMargins().left() == int(max - left1)
		&& qwtPlot2->contentsMargins().left() == int(max - left2))
		return; 

	if (qwtPlot1->contentsMargins().left() != int(max - left1))
	{
		qwtPlot1->setContentsMargins(max - left1, 0, 0, 0);
		qwtPlot1->replot();
	}
	if (qwtPlot2->contentsMargins().left() != int(max - left2))
	{
		qwtPlot2->setContentsMargins(max - left2, 0, 0, 0);
		qwtPlot2->replot();
	}

	//::OutputDebugString(QString("%1 %2\n").arg(left1).arg(left2).toStdWString().c_str());
}

void updateMargins(QList<QwtPlot*>& qwtPlots) {
	if (qwtPlots.isEmpty())
	{
		return;
	}

	int maxLeft = 0;
	for (int i=0;i< qwtPlots.size();++i)
	{
		int left = qwtPlots[i]->axisWidget(QwtPlot::yLeft)->geometry().width();
		if (i==0)
		{
			maxLeft = left; 
		}
		else {
			maxLeft = qMax(maxLeft, left); 
		} 
	}

	for (int i = 0; i < qwtPlots.size(); ++i) {
		int left = qwtPlots[i]->axisWidget(QwtPlot::yLeft)->geometry().width();
		if (qwtPlots[i]->contentsMargins().left() != int(maxLeft - left))
		{
			qwtPlots[i]->setContentsMargins(maxLeft - left, 0, 0, 0);
			qwtPlots[i]->replot();
		}
	}
}


using namespace std;
VolatilityCurvePlot::VolatilityCurvePlot(ExchangeId exchangeId_, QString underlyingId_, QDate expiryDate_, shared_ptr<VolatilityCurve> volatilityCurve_, QWidget *parent)
	: QwtPlot(parent), _exchangeId(exchangeId_), _underlyingId(underlyingId_), _expiryDate(expiryDate_), _curve(volatilityCurve_)
{
	//setContextMenuPolicy(Qt::CustomContextMenu);
	//connect(this, &VolatilityCurvePlot::customContextMenuRequested, this, &VolatilityCurvePlot::onCustomContextMenuRequested);
}

void VolatilityCurvePlot::initialize()
{
	_tradeCallColor.setAlphaF(0.75);
	_tradeFullCallColor.setAlphaF(0.75);
	_tradePutColor.setAlphaF(0.5);
	_tradeFullPutColor.setAlphaF(0.75);

	_title.setText(_underlyingId + " " + _expiryDate.toString("yyyy-MM-dd"));
	setTitle(_title);
	titleLabel()->installEventFilter(this);

	canvas()->setStyleSheet(
		QString("border: 1px solid Gray;")
		+ "background-color: rgb(" + QString::number(_backgroundColor.red()) + "," + QString::number(_backgroundColor.green()) + "," + QString::number(_backgroundColor.blue()) + ");");
	QwtPlotCanvas *canvas = qobject_cast<QwtPlotCanvas*>(this->canvas());
	canvas->installEventFilter(this);
	canvas->setFocusPolicy(Qt::StrongFocus);
	canvas->setFocusIndicator(QwtPlotCanvas::ItemFocusIndicator);
	canvas->setFocus();

	initializeGrid();
	initializeFutureReferenceMark();
	initializeImpliedVolatilityPoints();
	initializeImpliedTradePoints();
	initializeExcludedImpliedVolatilityPoints();
	initializeImpliedVolatilityAreas();
	initializeFittedLine();
	initializeControlPoints();
	initializeInfoLabel();

	_magnifier = make_shared<QCustomPlotMagnifier/*QwtPlotMagnifier*/>(this->canvas());
	_panner = make_shared<QwtPlotPanner>(this->canvas());
	_panner->setEnabled(false);
	_zoomer = make_shared<QwtPlotZoomer>(this->canvas());
	_zoomer->setMousePattern(QwtEventPattern::MouseSelect2, Qt::RightButton, Qt::ShiftModifier);
	axisScaleEngine(QwtPlot::xBottom)->setAttribute(QwtScaleEngine::Floating, true);
	axisScaleEngine(QwtPlot::yLeft)->setAttribute(QwtScaleEngine::Floating, true);
	setAxisScale(xBottom, _curve->minSpot, _curve->maxSpot);
	setAxisScale(yLeft, _curve->minSigma, _curve->maxSigma);
	updatePlot();
	_updateTimer = make_shared<QTimer>();
	_updateTimer->setInterval(_refreshInterval);
	connect(_updateTimer.get(), &QTimer::timeout, this, &VolatilityCurvePlot::updatePlot);
	_updateTimer->start();

	setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Preferred);
	setMinimumSize(0, 0);

	// 缩放时同步plot [2/28/2020 liujl5]
	//this->enableAxis(QwtPlot::xBottom, false);
	_zoomer->setMousePattern(QwtEventPattern::MouseSelect3, Qt::RightButton);
	connect(_zoomer.get(), &QwtPlotZoomer::zoomed, [=](const QRectF &rect) {
		if (_riskPlot)
		{
			_riskPlot->setAxisScale(QwtPlot::xBottom, rect.left(), rect.right());
			_riskPlot->replot();
			//updateMargins(this, _riskPlot); 
		}
		emit repoted();
	});
	connect(_magnifier.get(), &QCustomPlotMagnifier::sig_rescaled, [=]() {

		if (_riskPlot)
		{
			const QwtScaleMap scaleMap = this->canvasMap(QwtPlot::xBottom);
			double v1 = scaleMap.s1();
			double v2 = scaleMap.s2();
			_riskPlot->setAxisScale(QwtPlot::xBottom, v1,v2);
			_riskPlot->replot(); 
			//updateMargins(this, _riskPlot); 
		}
		emit repoted();
	});
}

void VolatilityCurvePlot::setVolatilityRiskPlot(VolatilityRiskPlot* plot)
{ 
	_riskPlot = plot;
	_riskPlot->_curvePlot = this;
 	_riskPlot->setAxisScale(QwtPlot::xBottom, _curve->minSpot, _curve->maxSpot);
 	_riskPlot->replot();
 	updateMargins(this, _riskPlot);
	_riskPlot->hide();
}

void VolatilityCurvePlot::setVolatilityRiskVisible(bool visible)
{
	if (visible)
	{
		this->enableAxis(QwtPlot::xBottom, false);
		_riskPlot->show();
		_riskPlot->replot();
		updateMargins(this, _riskPlot);
	}
	else
	{
		_riskPlot->hide();
		this->enableAxis(QwtPlot::xBottom, true);
	
	}
}

void VolatilityCurvePlot::setCurrentCurve(std::shared_ptr<VolatilityCurve> curve_)
{
	_curve.swap(curve_);
	initialize();
}

void VolatilityCurvePlot::initializeGrid()
{
	_grid = new QwtPlotGrid;
	_grid->enableXMin(true);
	_grid->enableYMin(true);
	_grid->enableX(true);
	_grid->enableY(true);
	_grid->setMajorPen(Qt::gray, 0, Qt::SolidLine);
	_grid->setMinorPen(Qt::gray, 0, Qt::DotLine);
	_grid->attach(this);
}

void VolatilityCurvePlot::initializeInfoLabel()
{
	_infoLabel = new QwtPlotTextLabel();
	_infoText = new QwtText();
	QFont font = QFont();
	font.setPointSize(12);
	_infoText->setFont(font);
	_infoText->setRenderFlags(Qt::AlignBottom | Qt::AlignRight);
	_infoLabel->setText(*_infoText);
	_infoLabel->attach(this);
}

void VolatilityCurvePlot::setInfoText(const QString& info_)
{
	_infoText->setText(info_);
	_infoLabel->setText(*_infoText);
}

void VolatilityCurvePlot::updatePlot()
{
	_blingFlag = !_blingFlag;
	QSize tradeSymbolSize;
	if (_blingFlag)
	{
		tradeSymbolSize = QSize(_noticeSymbolSize, _noticeSymbolSize);
	}
	else
	{
		tradeSymbolSize = QSize(_normalSymbolSize, _normalSymbolSize);
	}
	QwtSymbol::Style bidStyle = QwtSymbol::UTriangle;
	QwtSymbol::Style askStyle = QwtSymbol::DTriangle;
	QBrush tradeCallBrush(_tradeCallColor);
	QBrush tradeFullCallBrush(_tradeFullCallColor);
	QBrush tradePutBrush(_tradePutColor);
	QBrush tradeFullPutBrush(_tradeFullPutColor);
	QPen callPen(_callColor, 1, Qt::SolidLine, Qt::RoundCap);
	QPen putPen(_putColor, 1, Qt::SolidLine, Qt::RoundCap);

	_putTradeAsk->setSymbol(new QwtSymbol(askStyle, tradePutBrush, putPen, tradeSymbolSize));
	_putTradeFullAsk->setSymbol(new QwtSymbol(askStyle, tradeFullPutBrush, putPen, tradeSymbolSize));
	_putTradeBid->setSymbol(new QwtSymbol(bidStyle, tradePutBrush, putPen, tradeSymbolSize));
	_putTradeFullBid->setSymbol(new QwtSymbol(bidStyle, tradeFullPutBrush, putPen, tradeSymbolSize));
	_callTradeAsk->setSymbol(new QwtSymbol(askStyle, tradeCallBrush, callPen, tradeSymbolSize));
	_callTradeFullAsk->setSymbol(new QwtSymbol(askStyle, tradeFullCallBrush, callPen, tradeSymbolSize));
	_callTradeBid->setSymbol(new QwtSymbol(bidStyle, tradeCallBrush, callPen, tradeSymbolSize));
	_callTradeFullBid->setSymbol(new QwtSymbol(bidStyle, tradeFullCallBrush, callPen, tradeSymbolSize));

	updateImpliedVolatilityPoints();
	updateExcludedImpliedVolatilityPoints();
	updateFittedCurve();
	updateControlPoints();
	_futureReferenceMarker->setValue(_curve->futureReference, 0.0);
	replot();
// 	if (_riskPlot)
// 	{
// 		_riskPlot->replot();
// 		updateMargins(this, _riskPlot);
// 	}
	emit repoted();
}

bool VolatilityCurvePlot::isValidPoint(double y)
{
	return abs(y) > EPSILON_FOR_EQUALITY_COMPARISON && abs(y - 1.0) > EPSILON_FOR_EQUALITY_COMPARISON;
}

void VolatilityCurvePlot::updateImpliedVolatilityPoints()
{
	auto pPairInstruments = InstrumentDataModel::getInstance().getInstrumentForExpiry(_exchangeId, _underlyingId, _expiryDate);

	QPolygonF _callBidVolatilityForStrike;
	QPolygonF _callAskVolatilityForStrike;
	QPolygonF _callMidVolatilityForStrike;
	QPolygonF _putBidVolatilityForStrike;
	QPolygonF _putAskVolatilityForStrike;
	QPolygonF _putMidVolatilityForStrike;

	QPolygonF _callBidTradedPoints;
	QPolygonF _callAskTradedPoints;
	QPolygonF _putAskTradedPoints;
	QPolygonF _putBidTradedPoints;
	QPolygonF _callBidTradedFullPoints;
	QPolygonF _callAskTradedFullPoints;
	QPolygonF _putAskTradedFullPoints;
	QPolygonF _putBidTradedFullPoints;

	QVector<QwtIntervalSample> callRangeData;
	QVector<QwtIntervalSample> putRangeData;

	//  [2/29/2020 liujl5]
	QPolygonF _riskForStrike;  

	for (auto pPairInstrument : pPairInstruments)
	{
		auto pCallInstrument = pPairInstrument.first;
		auto pPutInstrument = pPairInstrument.second;
		
		if (_riskPlot)
		{
			double strike = 0;
			double strikeRisk = 0;
			if (pCallInstrument)
			{
				strike = (double)pCallInstrument->strike / pCallInstrument->minTickMultiplier;
				auto risk = RiskSourceModel::getInstance().getRiskByInstrumentId(pCallInstrument->instrumentId);
				if (risk.instrumentId == pCallInstrument->instrumentId)
				{
					switch (_riskPlot->_riskType)
					{
					case RiskPlotType::DELTA:
						strikeRisk += risk.skewCashDelta;
						break;
					case RiskPlotType::GAMMA:
						strikeRisk += risk.skewCashGamma;
						break;
					case RiskPlotType::THETA:
						strikeRisk += risk.theta;
						break;
					case RiskPlotType::VEGA:
						strikeRisk += risk.vega;
						break;
					default:
						break;
					}
				}
			}
			if (pPutInstrument)
			{
				strike = (double)pPutInstrument->strike / pPutInstrument->minTickMultiplier;
				auto risk = RiskSourceModel::getInstance().getRiskByInstrumentId(pPutInstrument->instrumentId);
				if (risk.instrumentId == pPutInstrument->instrumentId)
				{
					switch (_riskPlot->_riskType)
					{
					case RiskPlotType::DELTA:
						strikeRisk += risk.skewCashDelta;
						break;
					case RiskPlotType::GAMMA:
						strikeRisk += risk.skewCashGamma;
						break;
					case RiskPlotType::THETA:
						strikeRisk += risk.theta;
						break;
					case RiskPlotType::VEGA:
						strikeRisk += risk.vega;
						break;
					default:
						break;
					}
				}
			}
			if (pCallInstrument || pPutInstrument)
			{
				_riskForStrike += QPointF(strike, strikeRisk);
			}
		}

		if (pCallInstrument && !pCallInstrument->isExcludeFromCurveFitting)
		{
			auto &instrument = *pCallInstrument;
			double strike = OptionPricingUtilities::getX(instrument); 
			if (instrument.marketAskVolume)
			{
				auto askTraded = instrument.askSideTraded[0];
				if (askTraded)
				{
					if (askTraded >= instrument.askSideAllowed[0])
					{
						_callAskTradedFullPoints += QPointF(strike, instrument.askImpliedVolatility);
					}
					else
					{
						if (_blingData.contains(instrument.instrumentId))
						{
							auto& blingCondition = _blingData[instrument.instrumentId];
							if (blingCondition.lastAskTradedVolume == askTraded)
							{
								if (blingCondition.askBlingCount)
								{
									--blingCondition.askBlingCount;
								}
							}
							else
							{
								blingCondition.lastAskTradedVolume = askTraded;
								blingCondition.askBlingCount = _tradeBlingTime;
							}

							if (blingCondition.askBlingCount)
							{
								_callAskTradedPoints += QPointF(strike, instrument.askImpliedVolatility);
							}
							else
							{
								_callAskVolatilityForStrike += QPointF(strike, instrument.askImpliedVolatility);
							}
						}
						else
						{
							_blingData[instrument.instrumentId].lastAskTradedVolume = askTraded;
							_blingData[instrument.instrumentId].askBlingCount = _tradeBlingTime;
							_callAskTradedPoints += QPointF(strike, instrument.askImpliedVolatility);
						}
					}
				}
				else
				{
					_callAskVolatilityForStrike += QPointF(strike, instrument.askImpliedVolatility);
				}
			}
			if (instrument.marketBidVolume)
			{
				auto bidTraded = instrument.bidSideTraded[0];
				if (bidTraded)
				{
					if (bidTraded >= instrument.bidSideAllowed[0])
					{
						_callBidTradedFullPoints += QPointF(strike, instrument.bidImpliedVolatility);
					}
					else
					{
						if (_blingData.contains(instrument.instrumentId))
						{
							auto& blingCondition = _blingData[instrument.instrumentId];
							if (blingCondition.lastBidTradedVolume == bidTraded)
							{
								if (blingCondition.bidBlingCount)
								{
									--blingCondition.bidBlingCount;
								}
							}
							else
							{
								blingCondition.lastBidTradedVolume = bidTraded;
								blingCondition.bidBlingCount = _tradeBlingTime;
							}

							if (blingCondition.bidBlingCount)
							{
								_callBidTradedPoints += QPointF(strike, instrument.bidImpliedVolatility);
							}
							else
							{
								_callBidVolatilityForStrike += QPointF(strike, instrument.bidImpliedVolatility);
							}
						}
						else
						{
							_blingData[instrument.instrumentId].lastBidTradedVolume = bidTraded;
							_blingData[instrument.instrumentId].bidBlingCount = _tradeBlingTime;
							_callBidTradedPoints += QPointF(strike, instrument.bidImpliedVolatility);
						}
					}
				}
				else
				{
					_callBidVolatilityForStrike += QPointF(strike, instrument.bidImpliedVolatility);
				}
			}
			if (instrument.marketBidVolume && instrument.marketAskVolume)
			{
				_callMidVolatilityForStrike += QPointF(strike, (instrument.askImpliedVolatility + instrument.bidImpliedVolatility)*0.5);
			}

			if(isValidPoint(instrument.askImpliedVolatility) && isValidPoint(instrument.bidImpliedVolatility))
			{
				callRangeData += QwtIntervalSample(strike, QwtInterval(instrument.bidImpliedVolatility, instrument.askImpliedVolatility));
			}
			else if (isValidPoint(instrument.askImpliedVolatility))
			{
				callRangeData += QwtIntervalSample(strike, QwtInterval(instrument.askImpliedVolatility, instrument.askImpliedVolatility));
			}
			else if (isValidPoint(instrument.bidImpliedVolatility))
			{
				callRangeData += QwtIntervalSample(strike, QwtInterval(instrument.bidImpliedVolatility, instrument.bidImpliedVolatility));
			}
		}
		if (pPutInstrument && !pPutInstrument->isExcludeFromCurveFitting)
		{
			auto &instrument = *pPutInstrument;
			double strike = OptionPricingUtilities::getX(instrument);
			if (instrument.marketAskVolume)
			{
				auto askTraded = instrument.askSideTraded[0];
				if (askTraded)
				{
					if (askTraded >= instrument.askSideAllowed[0])
					{
						_putAskTradedFullPoints += QPointF(strike, instrument.askImpliedVolatility);
					}
					else
					{
						if (_blingData.contains(instrument.instrumentId))
						{
							auto& blingCondition = _blingData[instrument.instrumentId];
							if (blingCondition.lastAskTradedVolume == askTraded)
							{
								if (blingCondition.askBlingCount)
								{
									--blingCondition.askBlingCount;
								}
							}
							else
							{
								blingCondition.lastAskTradedVolume = askTraded;
								blingCondition.askBlingCount = _tradeBlingTime;
							}

							if (blingCondition.askBlingCount)
							{
								_putAskTradedPoints += QPointF(strike, instrument.askImpliedVolatility);
							}
							else
							{
								_putAskVolatilityForStrike += QPointF(strike, instrument.askImpliedVolatility);
							}
						}
						else
						{
							_blingData[instrument.instrumentId].lastAskTradedVolume = askTraded;
							_blingData[instrument.instrumentId].askBlingCount = _tradeBlingTime;
							_putAskTradedPoints += QPointF(strike, instrument.askImpliedVolatility);
						}
					}
				}
				else
				{
					_putAskVolatilityForStrike += QPointF(strike, instrument.askImpliedVolatility);
				}
			}
			if (instrument.marketBidVolume)
			{
				auto bidTraded = instrument.bidSideTraded[0];
				if (bidTraded)
				{
					if (bidTraded >= instrument.bidSideAllowed[0])
					{
						_putBidTradedFullPoints += QPointF(strike, instrument.bidImpliedVolatility);
					}
					else
					{
						if (_blingData.contains(instrument.instrumentId))
						{
							auto& blingCondition = _blingData[instrument.instrumentId];
							if (blingCondition.lastBidTradedVolume == bidTraded)
							{
								if (blingCondition.bidBlingCount)
								{
									--blingCondition.bidBlingCount;
								}
							}
							else
							{
								blingCondition.lastBidTradedVolume = bidTraded;
								blingCondition.bidBlingCount = _tradeBlingTime;
							}

							if (blingCondition.bidBlingCount)
							{
								_putBidTradedPoints += QPointF(strike, instrument.bidImpliedVolatility);
							}
							else
							{
								_putBidVolatilityForStrike += QPointF(strike, instrument.bidImpliedVolatility);
							}
						}
						else
						{
							_blingData[instrument.instrumentId].lastBidTradedVolume = bidTraded;
							_blingData[instrument.instrumentId].bidBlingCount = _tradeBlingTime;
							_putBidTradedPoints += QPointF(strike, instrument.bidImpliedVolatility);
						}
					}
				}
				else
				{
					_putBidVolatilityForStrike += QPointF(strike, instrument.bidImpliedVolatility);
				}
			}
			if (instrument.marketBidVolume && instrument.marketAskVolume)
			{
				_putMidVolatilityForStrike += QPointF(strike, (instrument.askImpliedVolatility + instrument.bidImpliedVolatility)*0.5);
			}

			if (isValidPoint(instrument.askImpliedVolatility) && isValidPoint(instrument.bidImpliedVolatility))
			{
				putRangeData += QwtIntervalSample(strike, QwtInterval(instrument.bidImpliedVolatility, instrument.askImpliedVolatility));
			}
			else if (isValidPoint(instrument.askImpliedVolatility))
			{
				putRangeData += QwtIntervalSample(strike, QwtInterval(instrument.askImpliedVolatility, instrument.askImpliedVolatility));
			}
			else if (isValidPoint(instrument.bidImpliedVolatility))
			{
				putRangeData += QwtIntervalSample(strike, QwtInterval(instrument.bidImpliedVolatility, instrument.bidImpliedVolatility));
			}
		}
	}

	_putAsk->setSamples(_putAskVolatilityForStrike);
	_putBid->setSamples(_putBidVolatilityForStrike);
	_putMid->setSamples(_putMidVolatilityForStrike);
	_callAsk->setSamples(_callAskVolatilityForStrike);
	_callBid->setSamples(_callBidVolatilityForStrike);
	_callMid->setSamples(_callMidVolatilityForStrike);
	
	_putTradeAsk->setSamples(_putAskTradedPoints);
	_putTradeFullAsk->setSamples(_putAskTradedFullPoints);
	_putTradeBid->setSamples(_putBidTradedPoints);
	_putTradeFullBid->setSamples(_putBidTradedFullPoints);
	_callTradeAsk->setSamples(_callAskTradedPoints);
	_callTradeFullAsk->setSamples(_callAskTradedFullPoints);
	_callTradeBid->setSamples(_callBidTradedPoints);
	_callTradeFullBid->setSamples(_callBidTradedFullPoints);

	_putArea->setSamples(putRangeData);
	_callArea->setSamples(callRangeData);

	//  [2/28/2020 ljl]
	if (_riskPlot)
	{
// 		for (int i=0;i<100;++i)
// 		{
// 			_riskForStrike << QPointF(10 * i, qrand() * 100.0/RAND_MAX);
// 		}
//		_riskForStrike << QPointF(10, 2.5) << QPointF(100, 12.5) << QPointF(160, 250.5);
		_riskPlot->_riskCurve->setSamples(_riskForStrike);
	}
}

void VolatilityCurvePlot::initializeImpliedTradePoints()
{
	_putTradeAsk = new QwtPlotCurve("Scattered Points");
	_putTradeFullAsk = new QwtPlotCurve("Scattered Points");
	_putTradeBid = new QwtPlotCurve("Scattered Points");
	_putTradeFullBid = new QwtPlotCurve("Scattered Points");
	_callTradeAsk = new QwtPlotCurve("Scattered Points");
	_callTradeFullAsk = new QwtPlotCurve("Scattered Points");
	_callTradeBid = new QwtPlotCurve("Scattered Points");
	_callTradeFullBid = new QwtPlotCurve("Scattered Points");

	_putTradeAsk->setStyle(QwtPlotCurve::Dots);
	_putTradeFullAsk->setStyle(QwtPlotCurve::Dots);
	_putTradeBid->setStyle(QwtPlotCurve::Dots);
	_putTradeFullBid->setStyle(QwtPlotCurve::Dots);
	_callTradeAsk->setStyle(QwtPlotCurve::Dots);
	_callTradeFullAsk->setStyle(QwtPlotCurve::Dots);
	_callTradeBid->setStyle(QwtPlotCurve::Dots);
	_callTradeFullBid->setStyle(QwtPlotCurve::Dots);

	QSize tradeSymbolSize(_normalSymbolSize, _normalSymbolSize);
	QwtSymbol::Style bidStyle = QwtSymbol::UTriangle;
	QwtSymbol::Style askStyle = QwtSymbol::DTriangle;
	QBrush tradeCallBrush(_tradeCallColor);
	QBrush tradeFullCallBrush(_tradeFullCallColor);
	QBrush tradePutBrush(_tradePutColor);
	QBrush tradeFullPutBrush(_tradeFullPutColor);
	QPen callPen(_callColor, 1, Qt::SolidLine, Qt::RoundCap);
	QPen putPen(_putColor, 1, Qt::SolidLine, Qt::RoundCap);

	_putTradeAsk->setSymbol(new QwtSymbol(askStyle, tradePutBrush, putPen, tradeSymbolSize));
	_putTradeFullAsk->setSymbol(new QwtSymbol(askStyle, tradeFullPutBrush, putPen, tradeSymbolSize));
	_putTradeBid->setSymbol(new QwtSymbol(bidStyle, tradePutBrush, putPen, tradeSymbolSize));
	_putTradeFullBid->setSymbol(new QwtSymbol(bidStyle, tradeFullPutBrush, putPen, tradeSymbolSize));
	_callTradeAsk->setSymbol(new QwtSymbol(askStyle, tradeCallBrush, callPen, tradeSymbolSize));
	_callTradeFullAsk->setSymbol(new QwtSymbol(askStyle, tradeFullCallBrush, callPen, tradeSymbolSize));
	_callTradeBid->setSymbol(new QwtSymbol(bidStyle, tradeCallBrush, callPen, tradeSymbolSize));
	_callTradeFullBid->setSymbol(new QwtSymbol(bidStyle, tradeFullCallBrush, callPen, tradeSymbolSize));

	_putTradeAsk->attach(this);
	_putTradeFullAsk->attach(this);
	_putTradeBid->attach(this);
	_putTradeFullBid->attach(this);
	_callTradeAsk->attach(this);
	_callTradeFullAsk->attach(this);
	_callTradeBid->attach(this);
	_callTradeFullBid->attach(this);

	_impliedVolatilityCurves.push_back(_putTradeAsk);
	_impliedVolatilityCurves.push_back(_putTradeFullAsk);
	_impliedVolatilityCurves.push_back(_putTradeBid);
	_impliedVolatilityCurves.push_back(_putTradeFullBid);
	_impliedVolatilityCurves.push_back(_callTradeAsk);
	_impliedVolatilityCurves.push_back(_callTradeFullAsk);
	_impliedVolatilityCurves.push_back(_callTradeBid);
	_impliedVolatilityCurves.push_back(_callTradeFullBid);
}

void VolatilityCurvePlot::updateExcludedImpliedVolatilityPoints()
{
	auto pPairInstruments = InstrumentDataModel::getInstance().getInstrumentForExpiry(_exchangeId, _underlyingId, _expiryDate);

	QPolygonF _callBidVolatilityForStrike;
	QPolygonF _callAskVolatilityForStrike;
	QPolygonF _callMidVolatilityForStrike;
	QPolygonF _putBidVolatilityForStrike;
	QPolygonF _putAskVolatilityForStrike;
	QPolygonF _putMidVolatilityForStrike;
	for (auto pPairInstrument : pPairInstruments)
	{
		auto pCallInstrument = pPairInstrument.first; 
		auto pPutInstrument = pPairInstrument.second;
		if (pCallInstrument && pCallInstrument->isExcludeFromCurveFitting)
		{
			auto &instrument = *pCallInstrument;
			double strike = OptionPricingUtilities::getX(instrument);
			double askVolatility = OptionPricingUtilities::getImpliedVolatility(BidAsk::ASK, instrument, _curve->minSigma, _curve->maxSigma);
			double bidVolatility = OptionPricingUtilities::getImpliedVolatility(BidAsk::BID, instrument, _curve->minSigma, _curve->maxSigma);
			_callAskVolatilityForStrike += QPointF(strike, askVolatility);
			_callBidVolatilityForStrike += QPointF(strike, bidVolatility);
			_callMidVolatilityForStrike += QPointF(strike, (askVolatility + bidVolatility)*0.5);

		}		
		if (pPutInstrument && pPutInstrument->isExcludeFromCurveFitting)
		{
			auto &instrument = *pPutInstrument;
			double strike = OptionPricingUtilities::getX(instrument);
			double askVolatility = OptionPricingUtilities::getImpliedVolatility(BidAsk::ASK, instrument, _curve->minSigma, _curve->maxSigma);
			double bidVolatility = OptionPricingUtilities::getImpliedVolatility(BidAsk::BID, instrument, _curve->minSigma, _curve->maxSigma);
			_putAskVolatilityForStrike += QPointF(strike, askVolatility);
			_putBidVolatilityForStrike += QPointF(strike, bidVolatility);
			_putMidVolatilityForStrike += QPointF(strike, (askVolatility + bidVolatility)*0.5);

		}
	}

	_putAskExcluded->setSamples(_putAskVolatilityForStrike);
	_putBidExcluded->setSamples(_putBidVolatilityForStrike);
	_putMidExcluded->setSamples(_putMidVolatilityForStrike);
	_callAskExcluded->setSamples(_callAskVolatilityForStrike);
	_callBidExcluded->setSamples(_callBidVolatilityForStrike);
	_callMidExcluded->setSamples(_callMidVolatilityForStrike);
}


void VolatilityCurvePlot::initializeImpliedVolatilityPoints()
{
	_callBid = new QwtPlotCurve("Scattered Points");
	_callMid = new QwtPlotCurve("Scattered Points");
	_callAsk = new QwtPlotCurve("Scattered Points");
	_putBid = new QwtPlotCurve("Scattered Points");
	_putMid = new QwtPlotCurve("Scattered Points");
	_putAsk = new QwtPlotCurve("Scattered Points");

	_callBid->setStyle(QwtPlotCurve::Dots);
	_callMid->setStyle(QwtPlotCurve::Dots);
	_callAsk->setStyle(QwtPlotCurve::Dots);
	_putBid->setStyle(QwtPlotCurve::Dots);
	_putMid->setStyle(QwtPlotCurve::Dots);
	_putAsk->setStyle(QwtPlotCurve::Dots);

	QwtSymbol::Style bidStyle = QwtSymbol::UTriangle;
	QwtSymbol::Style askStyle = QwtSymbol::DTriangle;
	QwtSymbol::Style midStyle = QwtSymbol::Cross;
	//小三角大小在此设置
	QSize size(8, 8);
	auto halfTransCallColor = _callColor;
	halfTransCallColor.setAlphaF(0.5);
	auto halfTransPutColor = _putColor;
	halfTransPutColor.setAlphaF(0.5);
	QBrush callBrush(halfTransCallColor);
	QBrush putBrush(halfTransPutColor);
	QPen callPen(_callColor, 1, Qt::SolidLine, Qt::RoundCap);
	QPen putPen(_putColor, 1, Qt::SolidLine, Qt::RoundCap);

	_callBid->setSymbol(new QwtSymbol(bidStyle, callBrush, callPen, size));
	_callMid->setSymbol(new QwtSymbol(midStyle, callBrush, callPen, size));
	_callAsk->setSymbol(new QwtSymbol(askStyle, callBrush, callPen, size));
	_putBid->setSymbol(new QwtSymbol(bidStyle, putBrush, putPen, size));
	_putMid->setSymbol(new QwtSymbol(midStyle, putBrush, putPen, size));
	_putAsk->setSymbol(new QwtSymbol(askStyle, putBrush, putPen, size));

	_callBid->attach(this);
	_callMid->attach(this);
	_callAsk->attach(this);
	_putBid->attach(this);
	_putMid->attach(this);
	_putAsk->attach(this);

	_impliedVolatilityCurves.push_back(_callBid);
	_impliedVolatilityCurves.push_back(_callMid);
	_impliedVolatilityCurves.push_back(_callAsk);
	_impliedVolatilityCurves.push_back(_putBid);
	_impliedVolatilityCurves.push_back(_putMid);
	_impliedVolatilityCurves.push_back(_putAsk);

}

void VolatilityCurvePlot::initializeImpliedVolatilityAreas()
{
	_callArea = new QwtPlotIntervalCurve("Call Area");
	_callArea->setRenderHint(QwtPlotItem::RenderAntialiased);
	auto callAreaColor = _callColor;
	callAreaColor.setAlphaF(0.15);
	_callArea->setBrush(QBrush(callAreaColor));
	_callArea->setPen(QPen(_transparentColor));
	_callArea->setStyle(QwtPlotIntervalCurve::Tube);
	_callArea->attach(this);

	_putArea = new QwtPlotIntervalCurve("Put Area");
	_putArea->setRenderHint(QwtPlotItem::RenderAntialiased);
	auto putAreaColor = _putColor;
	putAreaColor.setAlphaF(0.15);
	_putArea->setBrush(QBrush(putAreaColor));
	_putArea->setPen(QPen(_transparentColor));
	_putArea->setStyle(QwtPlotIntervalCurve::Tube);
	_putArea->attach(this);
}

void VolatilityCurvePlot::initializeExcludedImpliedVolatilityPoints()
{
	_callBidExcluded = new QwtPlotCurve("Scattered Points");
	_callMidExcluded = new QwtPlotCurve("Scattered Points");
	_callAskExcluded = new QwtPlotCurve("Scattered Points");
	_putBidExcluded = new QwtPlotCurve("Scattered Points");
	_putMidExcluded = new QwtPlotCurve("Scattered Points");
	_putAskExcluded = new QwtPlotCurve("Scattered Points");

	_callBidExcluded->setStyle(QwtPlotCurve::Dots);
	_callMidExcluded->setStyle(QwtPlotCurve::Dots);
	_callAskExcluded->setStyle(QwtPlotCurve::Dots);
	_putBidExcluded->setStyle(QwtPlotCurve::Dots);
	_putMidExcluded->setStyle(QwtPlotCurve::Dots);
	_putAskExcluded->setStyle(QwtPlotCurve::Dots);

	QwtSymbol::Style bidStyle = QwtSymbol::UTriangle;
	QwtSymbol::Style askStyle = QwtSymbol::DTriangle;
	QwtSymbol::Style midStyle = QwtSymbol::Cross;
	//exclude点小三角大小在此设置
	QSize size(8, 8);
	auto halfTransCallColor = _callColor;
	halfTransCallColor.setAlphaF(0.5);
	auto halfTransPutColor = _putColor;
	halfTransPutColor.setAlphaF(0.5);
	QBrush callBrush(halfTransCallColor, Qt::HorPattern);
	QBrush putBrush(halfTransPutColor, Qt::HorPattern);
	QPen callPen(_callColor, 1, Qt::SolidLine, Qt::RoundCap);
	QPen putPen(_putColor, 1, Qt::SolidLine, Qt::RoundCap);

	_callBidExcluded->setSymbol(new QwtSymbol(bidStyle, callBrush, callPen, size));
	_callMidExcluded->setSymbol(new QwtSymbol(midStyle, callBrush, callPen, size));
	_callAskExcluded->setSymbol(new QwtSymbol(askStyle, callBrush, callPen, size));
	_putBidExcluded->setSymbol(new QwtSymbol(bidStyle, putBrush, putPen, size));
	_putMidExcluded->setSymbol(new QwtSymbol(midStyle, putBrush, putPen, size));
	_putAskExcluded->setSymbol(new QwtSymbol(askStyle, putBrush, putPen, size));

	_callBidExcluded->attach(this);
	_callMidExcluded->attach(this);
	_callAskExcluded->attach(this);
	_putBidExcluded->attach(this);
	_putMidExcluded->attach(this);
	_putAskExcluded->attach(this);

	_excludedImpliedVolatilityCurves.push_back(_callBidExcluded);
	_excludedImpliedVolatilityCurves.push_back(_callMidExcluded);
	_excludedImpliedVolatilityCurves.push_back(_callAskExcluded);
	_excludedImpliedVolatilityCurves.push_back(_putBidExcluded);
	_excludedImpliedVolatilityCurves.push_back(_putMidExcluded);
	_excludedImpliedVolatilityCurves.push_back(_putAskExcluded);
}

void VolatilityCurvePlot::initializeFittedLine()
{
	_fittedCurve = new QwtPlotCurve("Lines");
	_fittedCurve->setCurveAttribute(QwtPlotCurve::Fitted, true);
	_fittedCurve->setPen(_greenLineColor, 2);
	_fittedCurve->attach(this);

	old_fittedCurve = new QwtPlotCurve("OldLines");
	old_fittedCurve->setCurveAttribute(QwtPlotCurve::Fitted, true);
	old_fittedCurve->setPen(old_fittedCurveColor, 2, Qt::DotLine); 
	old_fittedCurve->attach(this);
}

void VolatilityCurvePlot::updateFittedCurve()
{
	auto xMin = axisScaleDiv(xBottom).lowerBound();
	auto xMax = axisScaleDiv(xBottom).upperBound();
	int nPoints = 200;
	double dx = (xMax - xMin) / (nPoints);
	double y;
	QPolygonF points;

	for (double x = xMin; x < xMax; x += dx)
	{
		y = _curve->getY(x);
		points += QPointF(x, y);
	}
	_fittedCurve->setSamples(points);
}

bool VolatilityCurvePlot::eventFilter(QObject *object, QEvent *event)
{
	if (object == canvas())
	{
		switch (event->type())
		{
		case QEvent::FocusIn:
		{
			showCursor(true);
			break;
		}
		case QEvent::FocusOut:
		{
			showCursor(false);
			break;
		}
		case QEvent::MouseButtonPress:
		{
			const QMouseEvent *mouseEvent = static_cast<QMouseEvent *>(event);
			if (!select(mouseEvent->pos()))
			{
				if (_isEditMode)
				{
					_panner->setEnabled(true);
					_panner->eventFilter(object, event);
				}
			}
			else
			{
				_panner->setEnabled(false);
			}
			emit canvasClicked(_expiryDate);
			return true;
		}
		case QEvent::MouseMove:
		{
			if (_isEditMode && !_selectedCurve)
			{
				_panner->eventFilter(object, event);
			}
			else
			{
				const QMouseEvent *mouseEvent = static_cast<QMouseEvent *>(event);
				handlePointsMoved(mouseEvent->pos());
			}
			return true;
		}
		case QEvent::MouseButtonDblClick:
		{
			auto mouseEvent = static_cast<QMouseEvent *>(event);
			if (mouseEvent->modifiers() & Qt::ControlModifier)
			{
				toggleExcludePoint(mouseEvent->pos());
			}
			else
			{
				emit doubleClicked(_expiryDate);
			}
			break;
		}
		default:
			break;
		}

		return QObject::eventFilter(object, event);
	}
	else if (object == titleLabel())
	{
		if (event->type() == QEvent::MouseButtonDblClick)
		{
			TradingPageFormMiniManager::getInstance().getTradingPageMini(_exchangeId, _underlyingId, _expiryDate)->pageShow();
			
			return QObject::eventFilter(object, event);
		}
	}

	return false;
}

bool VolatilityCurvePlot::select(const QPoint &pos)
{
	auto xValue = invTransform(xBottom, pos.x());
	auto yValue = invTransform(yLeft, pos.y());
	QwtPlotCurve *curve = Q_NULLPTR;
	double dist = numeric_limits<double>::max();
	int index = -1;

	for (auto &point : _controlPoints)
	{
		double d;
		int idx = point->closestPoint(pos, &d);
		if (d < dist)
		{
			curve = point;
			index = idx;
			dist = d;
		}
	}

	showCursor(false);
	_selectedCurve = Q_NULLPTR;
	_selectedPoint = -1;

	if (curve && dist < 10.0) // 10 pixels tolerance
	{
		_selectedCurve = curve;
		_selectedPoint = index;
		showCursor(true);
		return true;
	}
	return false;
}

void VolatilityCurvePlot::showCursor(bool showIt)
{
	if (_selectedCurve == Q_NULLPTR)
		return;

	QwtSymbol *symbol = const_cast<QwtSymbol *>(_selectedCurve->symbol());

	const QBrush brush = symbol->brush();
	if (showIt)
		symbol->setBrush(symbol->brush().color().dark(180));

	QwtPlotDirectPainter directPainter;
	directPainter.drawSeries(_selectedCurve, _selectedPoint, _selectedPoint);

	if (showIt)
		symbol->setBrush(brush); // reset brush
}

void VolatilityCurvePlot::initializeFutureReferenceMark()
{
	double F = _curve->futureReference;
	_futureReferenceMarker = new QwtPlotMarker();
	_futureReferenceMarker->setLabel(QwtText("Fref"));
	_futureReferenceMarker->setLabelAlignment(Qt::AlignBottom);
	_futureReferenceMarker->setLabelOrientation(Qt::Vertical);
	_futureReferenceMarker->setLineStyle(QwtPlotMarker::VLine);
	_futureReferenceMarker->setLinePen(QPen(_frefLineColor, 2, Qt::SolidLine));
	_futureReferenceMarker->setValue(F, 0.0);
	_futureReferenceMarker->attach(this);
}

void VolatilityCurvePlot::edit()
{
	_isEditMode = true;
	//_panner->setEnabled(false);
	_zoomer->setEnabled(false);
	_title.setColor(Qt::red);
	setTitle(_title);
}

void VolatilityCurvePlot::save()
{
	_isEditMode = false;
	_panner->setEnabled(false);
	_zoomer->setEnabled(true);
	_title.setColor(Qt::black);
	setTitle(_title);
}

void VolatilityCurvePlot::revert()
{
	_isEditMode = false;
	_panner->setEnabled(false);
	_zoomer->setEnabled(true);
	_title.setColor(Qt::black);
	setTitle(_title);
}

void VolatilityCurvePlot::focusIn()
{
	if (!_isFocusMode)
	{
		_isFocusMode = true;
		_title.setText(_underlyingId + " " + _expiryDate.toString("yyyy-MM-dd") + "*");
		setTitle(_title);
	}
}

void VolatilityCurvePlot::focusOut()
{
	if (_isFocusMode)
	{
		_isFocusMode = false;
		_title.setText(_underlyingId + " " + _expiryDate.toString("yyyy-MM-dd"));
		setTitle(_title);
	}
}

void VolatilityCurvePlot::setTitleBackgroundColor(QColor color_)
{
	_title.setBackgroundBrush(QBrush(color_));
	setTitle(_title);
}
  
void VolatilityCurvePlot::rescale()
{
	if (1)
	{
		double left = _curve->minSpot;
		double right = _curve->maxSpot;
		double center = (left+ right)/2;
		left = (left - center)*1.025 + center;
		right = (right - center)*1.025 + center;
		 
		// rescale逻辑修改 [7/7/2020 liujl5]
		// 先改x轴范围setAxisScale-->updateFittedCurve-->改y轴范围setAxisScale
		setAxisScale(xBottom, left, right);
		auto div = axisScaleDiv(xBottom);
		div.setLowerBound(left);
		div.setUpperBound(right);
		setAxisScaleDiv(xBottom,div);
		updateFittedCurve(); 
		QRectF rect = _fittedCurve->dataRect();
		setAxisScale(yLeft, rect.top(), rect.bottom());
		replot(); 
		emit repoted();
	}
	else {

		QVector<QRectF> rects;
		rects << _putAsk->boundingRect() << _putBid->boundingRect() << _callAsk->boundingRect() << _callBid->boundingRect();
		QVector<qreal> rights, lefts, tops, bottoms;
		for (auto& rect : rects)
		{
			if (rect.right() < rect.left() || rect.bottom() < rect.top())
			{
				continue;
			}
			rights += rect.right();
			lefts += rect.left();
			bottoms += rect.top();
			tops += rect.bottom();
		}
		if (rights.size() && lefts.size() && tops.size() && bottoms.size())
		{
			qSort(rights);
			qSort(lefts);
			qSort(tops);
			qSort(bottoms);
			auto xMax = rights.last();
			auto xMin = lefts.first();
			auto yMax = tops.last();
			auto yMin = bottoms.first();
			setAxisScale(xBottom, xMin, xMax);
			setAxisScale(yLeft, yMin, yMax);
			replot();
			// 		if (_riskPlot)
			// 		{
			// 			_riskPlot->setAxisScale(QwtPlot::xBottom, xMin, xMax);
			// 			_riskPlot->replot();
			// 			updateMargins(this, _riskPlot);
			// 		}
			emit repoted();

		}
	}

}

void VolatilityCurvePlot::toggleExcludePoint(QPoint const& pos_)
{
	double minDist = numeric_limits<double>::max();
	QPointF closestPoint;
	bool closestPointIncluded = false;
	for (auto curve : _impliedVolatilityCurves)
	{
		double dist;
		int index = curve->closestPoint(pos_, &dist);
		if (index != -1 && minDist > dist)
		{
			minDist = dist;
			closestPoint = curve->sample(index);
			closestPointIncluded = true;
		}
	}
	for (auto curve : _excludedImpliedVolatilityCurves)
	{
		double dist;
		int index = curve->closestPoint(pos_, &dist);
		if (index != -1 && minDist > dist)
		{
			minDist = dist;
			closestPoint = curve->sample(index);
			closestPointIncluded = false;
		}
	}

	if (minDist < 10)
	{
		if (closestPointIncluded)
		{
			InstrumentDataModel::getInstance().excludeStrikeFromCurveFitting(_exchangeId, _underlyingId, _expiryDate, closestPoint.x(), true);
		}
		else
		{
			InstrumentDataModel::getInstance().excludeStrikeFromCurveFitting(_exchangeId, _underlyingId, _expiryDate, closestPoint.x(), false);
		}
	}
}


void VolatilityCurvePlot::onShowBackupCurveToggled(bool checked_)
{
	_showBackupCurve = checked_;
	updatePlot();
}
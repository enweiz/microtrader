#pragma once

#include <QObject>
#include <QTimer>
#include <QWT\qwt_counter.h>
#include <QWT\qwt_plot.h>
#include <QWT\qwt_plot_canvas.h>
#include <QWT\qwt_plot_curve.h>
#include <QWT\qwt_plot_directpainter.h>
#include <QWT\qwt_plot_grid.h>
#include <QWT\qwt_plot_magnifier.h>
#include <QWT\qwt_plot_panner.h>
#include <QWT\qwt_plot_zoomer.h>
#include <QWT\qwt_plot_marker.h>
#include <QWT\qwt_plot_picker.h>
#include <QWT\qwt_picker_machine.h>
#include <QWT\qwt_symbol.h>
#include <QWT\qwt_text.h>
#include <QWT\qwt_plot_intervalcurve.h>
#include <QWT\qwt_plot_textlabel.h>
#include <memory>

#include "DataTypes.h"
#include "VolatilityManagerModel.h"

class QCustomPlotMagnifier :public QwtPlotMagnifier {
	Q_OBJECT

public:
	explicit QCustomPlotMagnifier(QWidget * widget) :QwtPlotMagnifier(widget) {

	}

signals:
	void sig_rescaled();

protected:
	virtual void rescale(double factor) {
		QwtPlotMagnifier::rescale(factor);
		emit sig_rescaled();
	}
};

void updateMargins(QwtPlot* qwtPlot1, QwtPlot* qwtPlot2);
void updateMargins(QList<QwtPlot*>& qwtPlots);
class VolatilityRiskPlot;
class VolatilityCurvePlot : public QwtPlot
{
	Q_OBJECT

public:
	VolatilityCurvePlot() = default;
	VolatilityCurvePlot(ExchangeId exchange_, QString underlying_, QDate expiryDate_, std::shared_ptr<VolatilityCurve> volatilityCurve_ = std::make_shared<VolatilityCurve>(), QWidget *parent = Q_NULLPTR);
	virtual ~VolatilityCurvePlot() = default;

	void setCurrentCurve(std::shared_ptr<VolatilityCurve> curve_);

	void initialize();
	virtual void updatePlot();

	void edit();
	void save();
	void revert();
	void setTitleBackgroundColor(QColor color_);
	void rescale();
	void focusIn();
	void focusOut();

	virtual void refit() {};
	bool isEdit() { return _isEditMode; }
	QString getCurveName() { return _curve ? _curve->curveName : ""; }


	//  [2/28/2020 ljl]
	void setVolatilityRiskPlot(VolatilityRiskPlot* plot);
	void setVolatilityRiskVisible(bool visible);
	VolatilityRiskPlot* getVolatilityRiskPlot() { return _riskPlot; }

signals:
	void canvasClicked(QDate expiryDate_);
	void doubleClicked(QDate expiryDate_);
	void repoted();

public slots:
	//  [9/16/2020 liujl5]
	void onShowBackupCurveToggled(bool checked_);

protected:
	void initializeGrid();
	void initializeFutureReferenceMark();
	void initializeImpliedVolatilityPoints();
	void initializeImpliedTradePoints();
	void initializeExcludedImpliedVolatilityPoints();
	void initializeImpliedVolatilityAreas();
	void initializeInfoLabel();

	bool isValidPoint(double y);

	void updateImpliedVolatilityPoints();
	void updateExcludedImpliedVolatilityPoints();

	virtual void updateFittedCurve();
	virtual void initializeFittedLine();
	virtual void updateControlPoints() {};
	virtual void initializeControlPoints() {};
	virtual void handlePointsMoved(const QPoint &pos) {};

	bool eventFilter(QObject *object, QEvent *event) override;

	virtual void showCursor(bool showIt);
	virtual bool select(const QPoint &pos);
	virtual void toggleExcludePoint(QPoint const&);

protected:
	ExchangeId _exchangeId = ExchangeId::EXCHANGE_UNINITIALIZED;
	QString _underlyingId;
	QDate _expiryDate;
	std::shared_ptr<VolatilityCurve> _curve;
	bool _isEditMode = false;
	bool _isFocusMode = false;

	QwtPlotGrid *_grid = Q_NULLPTR;
	QwtPlotMarker *_futureReferenceMarker = Q_NULLPTR;
	QwtPlotCurve *_fittedCurve = Q_NULLPTR;
	QwtText *_infoText = Q_NULLPTR;
	QwtPlotTextLabel *_infoLabel = Q_NULLPTR;
	void setInfoText(const QString& info_);

	//  [9/16/2020 liujl5]
	QwtPlotCurve * old_fittedCurve = Q_NULLPTR;
	QColor old_fittedCurveColor = QColor(218, 112, 214,160);
	bool _showBackupCurve = false;

	QwtPlotCurve *_callBid = Q_NULLPTR;
	QwtPlotCurve *_callMid = Q_NULLPTR;
	QwtPlotCurve *_callAsk = Q_NULLPTR;
	QwtPlotCurve *_putBid = Q_NULLPTR;
	QwtPlotCurve *_putMid = Q_NULLPTR;
	QwtPlotCurve *_putAsk = Q_NULLPTR;

	QwtPlotCurve *_putTradeAsk = Q_NULLPTR;
	QwtPlotCurve *_putTradeFullAsk = Q_NULLPTR;
	QwtPlotCurve *_putTradeBid = Q_NULLPTR;
	QwtPlotCurve *_putTradeFullBid = Q_NULLPTR;
	QwtPlotCurve *_callTradeAsk = Q_NULLPTR;
	QwtPlotCurve *_callTradeFullAsk = Q_NULLPTR;
	QwtPlotCurve *_callTradeBid = Q_NULLPTR;
	QwtPlotCurve *_callTradeFullBid = Q_NULLPTR;

	QVector<QwtPlotCurve*> _impliedVolatilityCurves;

	QwtPlotIntervalCurve *_callArea = Q_NULLPTR;
	QwtPlotIntervalCurve *_putArea = Q_NULLPTR;

	QwtPlotCurve *_callBidExcluded = Q_NULLPTR;
	QwtPlotCurve *_callMidExcluded = Q_NULLPTR;
	QwtPlotCurve *_callAskExcluded = Q_NULLPTR;
	QwtPlotCurve *_putBidExcluded = Q_NULLPTR;
	QwtPlotCurve *_putMidExcluded = Q_NULLPTR;
	QwtPlotCurve *_putAskExcluded = Q_NULLPTR;
	QVector<QwtPlotCurve*> _excludedImpliedVolatilityCurves;

	QVector<QwtPlotCurve*> _controlPoints;

	QwtPlotCurve *_selectedCurve = Q_NULLPTR;
	int _selectedPoint = -1;

	std::shared_ptr<QTimer> _updateTimer;
	std::shared_ptr<QwtPlotPanner> _panner;
	std::shared_ptr<QCustomPlotMagnifier/*QwtPlotMagnifier*/> _magnifier;
	std::shared_ptr<QwtPlotZoomer> _zoomer;

	QwtText _title;

private:
	QColor _backgroundColor{ 242, 236, 225 };
	QColor _callColor{ 185, 79, 94 };
	QColor _putColor{ 98, 97, 142 };
	QColor _greenLineColor{ 61, 179, 77 };
	QColor _transparentColor{ 0, 0, 0, 0 };
	QColor _frefLineColor{ 0, 106, 89 };
	QColor _tradeCallColor = QColor(Qt::red);
	QColor _tradeFullCallColor = QColor(Qt::darkRed);
	QColor _tradePutColor = QColor(Qt::blue);
	QColor _tradeFullPutColor = QColor(Qt::darkBlue);
	
	bool _blingFlag = false;
	int _refreshInterval = 1000;//ms
	int _tradeBlingTime = 40;//_refreshInterval时间的倍数
	int _normalSymbolSize = 12;
	int _noticeSymbolSize = 20;
	struct BlingCondition
	{
		int lastAskTradedVolume = 0;
		int askBlingCount = 0;

		int lastBidTradedVolume = 0;
		int bidBlingCount = 0;
	};
	QMap<QString, BlingCondition> _blingData;

	//  [2/28/2020 ljl]
	VolatilityRiskPlot* _riskPlot = nullptr; 
};

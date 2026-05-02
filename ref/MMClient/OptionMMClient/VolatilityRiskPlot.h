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
#include <QWT\qwt_scale_engine.h>
#include <QWT\qwt_plot_layout.h>
#include <memory>

#include "DataTypes.h"
#include "VolatilityManagerModel.h"

enum class RiskPlotType
{
	DELTA,
	THETA,
	VEGA,
	GAMMA,

	Count,
};

class VolatilityCurvePlot;
class VolatilityRiskPlot: public QwtPlot
{
    Q_OBJECT

public:
	VolatilityRiskPlot(ExchangeId exchangeId_, QString underlyingId_, QDate expiryDate_);
	~VolatilityRiskPlot()=default;
	 
	QwtScaleMap canvasMap(int axisId) const;
	void setInfoText(const QString& info_);

public slots:
	void slot_customContextMenuRequested(const QPoint &pos);

protected:
	void initialize();
	void initializeGrid();
	void initializeInfoLabel();
	ExchangeId _exchangeId = ExchangeId::EXCHANGE_UNINITIALIZED;
	QString _underlyingId;
	QDate _expiryDate;

    QwtPlotGrid*	_grid;
	QwtPlotCurve*   _riskCurve; 
	VolatilityCurvePlot* _curvePlot = nullptr;
	QColor _backgroundColor{ 242, 236, 225 };
	QColor _riskColor{ 185, 79, 94 };
	QwtPlotTextLabel* _infoLabel;
	QwtText*_infoText;
	RiskPlotType _riskType = RiskPlotType::VEGA;
	friend	class VolatilityCurvePlot;
};


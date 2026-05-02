#pragma once
#include <qwidget.h>

#include "VolatilityCurvePlot.h"
class VolatityCombinePlotWidget :
	public QWidget
{
public:
	VolatityCombinePlotWidget(VolatilityCurvePlot* curvePlot, VolatilityRiskPlot* riskPlot);


	void resizeEvent(QResizeEvent *event);
	void showEvent(QShowEvent *);


	VolatilityCurvePlot* _curvePlot = nullptr;
	VolatilityRiskPlot* _riskPlot = nullptr;
};


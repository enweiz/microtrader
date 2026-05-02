#include "VolatityCombinePlotWidget.h"
#include "VolatilityRiskPlot.h"
#include <QVBoxLayout>

VolatityCombinePlotWidget::VolatityCombinePlotWidget(VolatilityCurvePlot* curvePlot, VolatilityRiskPlot* riskPlot)
	:_curvePlot(curvePlot)
, _riskPlot(riskPlot){

	QVBoxLayout* layout = new QVBoxLayout(this);
	layout->setSpacing(0); 
	layout->addWidget(curvePlot, 1); 
	layout->addWidget(_riskPlot);

}
void VolatityCombinePlotWidget::resizeEvent(QResizeEvent *event) {
	QWidget::resizeEvent(event);
	if (_riskPlot)
	{
		updateMargins(_curvePlot, _riskPlot);
	}

}
void VolatityCombinePlotWidget::showEvent(QShowEvent * event) {
	QWidget::showEvent(event);
	if (_riskPlot)
	{
		updateMargins(_curvePlot, _riskPlot);
	}
}
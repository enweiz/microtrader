#include "VolatilityRiskPlot.h"
#include "VolatilityCurvePlot.h"
#include <QtWidgets>
#include <QMap>

class QCustomScaleEngine :public QwtLinearScaleEngine
{
public:
	QCustomScaleEngine(uint base = 10) :QwtLinearScaleEngine(base) {}

	virtual void autoScale(int maxNumSteps, double &x1, double &x2, double &stepSize) const
	{
		QwtLinearScaleEngine::autoScale(maxNumSteps, x1, x2, stepSize);

		if (x1 >= 0 && x2 >= 0)
		{
			x1 = 0;
		}
		else if (x1 <= 0 && x2 <= 0)
		{
			x2 = 0;
		}
		
		if (qAbs(x1 - x2) > 4 * stepSize)
		{
			//stepSize *= 2 * (int)log2(qAbs(x1 - x2) / stepSize);
			stepSize *= int(qAbs(x1 - x2) / (2 * stepSize));
		}
	}
};

QMap<RiskPlotType, QString> riskPlotTypeText
{
	{ RiskPlotType::DELTA, "Delta" },
	{ RiskPlotType::GAMMA, "Gamma" },
	{ RiskPlotType::THETA, "Theta" },
	{ RiskPlotType::VEGA, "Vega" },
};

QMap<ExchangeId, QMap<QString, QMap<QDate, RiskPlotType>>> g_mapRiskPlotTyps;
VolatilityRiskPlot::VolatilityRiskPlot(ExchangeId exchangeId_, QString underlyingId_, QDate expiryDate_)
	: _exchangeId(exchangeId_), _underlyingId(underlyingId_), _expiryDate(expiryDate_)
{
	initialize(); 
}

void VolatilityRiskPlot::initialize()
{
	initializeGrid();
	initializeInfoLabel();

	canvas()->setStyleSheet(
		QString("border: 1px solid Gray;")
		+ "background-color: rgb(" + QString::number(_backgroundColor.red()) + "," + QString::number(_backgroundColor.green()) + "," + QString::number(_backgroundColor.blue()) + ");");
	QwtPlotCanvas *canvas = qobject_cast<QwtPlotCanvas*>(this->canvas());
	//canvas->installEventFilter(this);
	canvas->setFocusPolicy(Qt::StrongFocus);
	canvas->setFocusIndicator(QwtPlotCanvas::ItemFocusIndicator);
	canvas->setFocus();

	_riskCurve = new QwtPlotCurve(); 
	_riskCurve->setPen(Qt::darkGray, 5);
	_riskCurve->setStyle(QwtPlotCurve::Sticks);
	_riskCurve->attach(this);
	
	setAxisScale(QwtPlot::yLeft, 0, 1, 1);
	setAxisAutoScale(QwtPlot::yLeft);
	setAxisScaleEngine(QwtPlot::yLeft, new QCustomScaleEngine());

	setContextMenuPolicy(Qt::CustomContextMenu);
	connect(this, &QWidget::customContextMenuRequested, this,&VolatilityRiskPlot::slot_customContextMenuRequested);

	auto& underlyingriskPlotType = g_mapRiskPlotTyps[_exchangeId][_underlyingId];
	if (underlyingriskPlotType.contains(_expiryDate))
	{
		_riskType = underlyingriskPlotType[_expiryDate];
	}
	else
	{
		underlyingriskPlotType[_expiryDate] = _riskType;
	}
	setInfoText(riskPlotTypeText[_riskType]);
}

void VolatilityRiskPlot::initializeGrid()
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

void VolatilityRiskPlot::initializeInfoLabel()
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

void VolatilityRiskPlot::setInfoText(const QString& info_)
{
	_infoText->setText(info_);
	_infoLabel->setText(*_infoText);
}

void VolatilityRiskPlot::slot_customContextMenuRequested(const QPoint &pos)
{
	QMenu* menu = new QMenu();
	
	for(int i = 0; i < static_cast<int>(RiskPlotType::Count); ++i)
	{
		auto type = static_cast<RiskPlotType>(i);
		QAction* action = new QAction();
		action->setCheckable(true);
		action->setChecked(type == _riskType);
		action->setText(riskPlotTypeText[type]);
		menu->addAction(action);
		connect(action, &QAction::triggered,
			[=]()
		{  
			_riskType = type;
			g_mapRiskPlotTyps[_exchangeId][_underlyingId][_expiryDate] = _riskType;
			setInfoText(riskPlotTypeText[type]);
			replot();
			if (_curvePlot)
			{
				_curvePlot->updatePlot();
			} 
		}); 
	}

	menu->exec(QCursor::pos());
}

QwtScaleMap VolatilityRiskPlot::canvasMap(int axisId) const
{
	//解决点击右键上下曲线图不一致的情况
	if (QwtPlot::xBottom != axisId)
	{
		return QwtPlot::canvasMap(axisId);
	}
	if (_curvePlot)
	{
		return _curvePlot->canvasMap(axisId);
	}


	QwtScaleMap map;
	if (!canvas())
		return map;

	map.setTransformation(axisScaleEngine(axisId)->transformation());

	const QwtScaleDiv &sd = axisScaleDiv(axisId);
	map.setScaleInterval(sd.lowerBound(), sd.upperBound());

	//    if ( axisEnabled( axisId ) )
	//    {
	//        const QwtScaleWidget *s = axisWidget( axisId );
	//        if ( axisId == yLeft || axisId == yRight )
	//        {
	//            double y = s->y() + s->startBorderDist() - canvas()->y();
	//            double h = s->height() - s->startBorderDist() - s->endBorderDist();
	//            map.setPaintInterval( y + h, y );
	//        }
	//        else
	//        {
	//            double x = s->x() + s->startBorderDist() - canvas()->x();
	//            double w = s->width() - s->startBorderDist() - s->endBorderDist();
	//            map.setPaintInterval( x, x + w );
	//        }
	//    }
	//    else
	{
		const QRect &canvasRect = canvas()->contentsRect();
// 		if (axisId == yLeft || axisId == yRight)
// 		{
// 			int top = 0;
// 			if (!plotLayout()->alignCanvasToScale(xTop))
// 				top = plotLayout()->canvasMargin(xTop);
// 
// 			int bottom = 0;
// 			if (!plotLayout()->alignCanvasToScale(xBottom))
// 				bottom = plotLayout()->canvasMargin(xBottom);
// 
// 			map.setPaintInterval(canvasRect.bottom() - bottom,
// 				canvasRect.top() + top);
// 		}
// 		else
// 		{ 
			int left = 0;
			if (!plotLayout()->alignCanvasToScale(yLeft))
				left = plotLayout()->canvasMargin(yLeft);

			int right = 0;
			if (!plotLayout()->alignCanvasToScale(yRight))
				right = plotLayout()->canvasMargin(yRight);

			map.setPaintInterval(canvasRect.left() + left,
				canvasRect.right() - right); 

// 		}
	}

	return map;
}

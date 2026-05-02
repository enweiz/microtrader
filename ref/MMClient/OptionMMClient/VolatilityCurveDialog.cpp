//这个文件就是DiagAllInOne，不实际调用，参考用

#include "VolatilityCurveDialog.h"

CurveDataTracker::CurveDataTracker(QWidget *canvas, SingleTab *fathertab)
	: QwtPlotPicker(canvas)
{
	this->FatherTab = fathertab;

	this->setStateMachine(new QwtPickerTrackerMachine());
	this->setTrackerMode(QwtPicker::AlwaysOn);//or ActiveOnly
}

QRect CurveDataTracker::trackerRect(const QFont& font) const
{
	//设定浮动信息框
	QRect r = QwtPlotPicker::trackerRect(font);
	r += QMargins(5, 5, 5, 5);//区域外扩
	return r;
}

QwtText CurveDataTracker::trackerText(const QPoint& pos) const
{
	QwtText trackerText;
	trackerText.setColor(Qt::black);
	trackerText.setBorderPen(QPen(Qt::gray));
	trackerText.setBackgroundBrush(QColor(255, 255, 255, 127));
	//QString info = this->FatherTab->getPointInfo(pos);
	//trackerText.setText(info);
	trackerText.setBorderRadius(5);
	return trackerText;
}

SingleTab::SingleTab(class DiagAllInOne *fatherdiag)
	: QObject()
{
	this->FatherDiag = fatherdiag;
}

void SingleTab::setthis(int tabcode, QVector<double> para)
{
	qRegisterMetaType<QVector<QPointF>>("QVector<QPointF>");
	qRegisterMetaType<QVector<double>>("QVector<double>");

	this->tabcode = tabcode;
	this->S = para.at(0);
	this->vc = para.at(1);
	this->sc = para.at(2);
	this->pc = para.at(3);
	this->cc = para.at(4);
	this->dc = para.at(5);
	this->uc = para.at(6);
	this->dsm = para.at(7);
	this->usm = para.at(8);
	this->Fatm = para.at(9);
	this->Fref = para.at(10);
	this->kdown = para.at(11);
	this->kup = para.at(12);
	this->baseofs = this->S - para.at(13);//S-S0
	this->r = para.at(14);
	this->T = para.at(15);

	this->xmin = 1.0;
	this->xmax = 5.0;

	this->ymin = 0.0;
	this->ymax = 1.0;

	this->SK = 0.0;
	this->KT = 3.0;

	this->axisfixflag = false;
	this->autofitSflag = false;
	this->Xseriesflag = false;

	this->d_selectedCurve = NULL;
	this->d_selectedPoint = -1;

	QwtPlotCanvas *canvas = qobject_cast<QwtPlotCanvas *>(this->qwtPlots->canvas());
	canvas->installEventFilter(this);

	canvas->setFocusPolicy(Qt::StrongFocus);
#ifndef QT_NO_CURSOR
	canvas->setCursor(Qt::PointingHandCursor);
#endif
	canvas->setFocusIndicator(QwtPlotCanvas::ItemFocusIndicator);
	canvas->setFocus();

	initchart();

	this->picker = new CurveDataTracker(this->qwtPlots->canvas(), this);

	connect(this->pushFitWing, SIGNAL(clicked()), this, SLOT(pushfitWing()));
	connect(this->pushFitBaseOffSet, SIGNAL(clicked()), this, SLOT(pushfitS()));
	connect(this->pushFindFref, SIGNAL(clicked()), this, SLOT(setautoFref()));
	connect(this->checkAutoFitBaseOffSet, SIGNAL(clicked()), this, SLOT(changefitScond()));
	connect(this->checkAutoFitWing, SIGNAL(clicked()), this, SLOT(changefitwingcond()));
	connect(this->checkFitMethod, SIGNAL(clicked()), this, SLOT(changefitmethodcond()));
	connect(this->counterS, SIGNAL(valueChanged(double)), this, SLOT(setS(double)));
	connect(this->counterSK, SIGNAL(valueChanged(double)), this, SLOT(setSK(double)));
	connect(this->counterKT, SIGNAL(valueChanged(double)), this, SLOT(setKT(double)));
}

QString SingleTab::getPointInfo(const QPoint &pos)
{
	QString info = "";
//	double x = this->qwtPlots->invTransform(wingLine->xAxis(), pos.x());
//	double y = this->qwtPlots->invTransform(wingLine->yAxis(), pos.y());
//
//	auto X_it = this->Xseries.cbegin();
//	while (X_it != this->Xseries.cend())
//	{
//		if (abs(*X_it - x) < 0.025)
//		{
//			//理论波动率
//			double Sigtheo = getwingValue(*X_it);
//			//理论put
//			double Ptheo = Calculate::getAdjBlackScholes('p', this->S, *X_it, this->r, this->T, Sigtheo, this->SK, this->KT);
//			//理论call
//			double Ctheo = Calculate::getAdjBlackScholes('c', this->S, *X_it, this->r, this->T, Sigtheo, this->SK, this->KT);
//
//			info += QStringLiteral("<p align=\"left\"><font color=\"black\">&nbsp;X:%1</font><br />").arg(QString::number(*X_it, 'f', 2));
//			info += QStringLiteral("<font color=\"black\">&nbsp;Theo vol:%1</font><br />").arg(QString::number(Sigtheo, 'f', 4));
//			info += QStringLiteral("<font color=\"blue\">&nbsp;Theo put:%1</font><br />").arg(QString::number(Ptheo, 'f', 4));
//			info += QStringLiteral("<font color=\"red\">&nbsp;Theo call:%1</font></p>").arg(QString::number(Ctheo, 'f', 4));
//
//			break;
//		}
//		X_it++;
//	}
//
	return info;
}

void SingleTab::initchart()
{
	this->qwtPlots->canvas()->setStyleSheet(
		"border: 1px solid Gray;"
		"background-color: rgb(242, 236, 225);");

	this->qwtPlots->setAxisAutoScale(QwtPlot::xBottom, true);
	//ui.qwtPlot->setAxisAutoScale(QwtPlot::yLeft, true);

	for (int i = 0; i < 6; i++)
		curve[i] = new QwtPlotCurve("Scattered Points");

	//put:蓝色, call:红色
	setCurve(curve[0], 'd', 'b');//put, ask
	setCurve(curve[1], 'u', 'b');//put, bid
	setCurve(curve[2], 'c', 'b');//put, price
	setCurve(curve[3], 'd', 'r');//call, ask
	setCurve(curve[4], 'u', 'r');//call, bid
	setCurve(curve[5], 'c', 'r');//call, price

	this->autofitS = true;
	this->checkAutoFitBaseOffSet->setChecked(true);
	this->autofitwing = true;
	this->checkAutoFitWing->setChecked(true);
	this->fitmethod = true;//true:Jacobi false:Linear
	this->checkFitMethod->setChecked(true);
	this->checkFitMethod->setText("Jacobi拟合");

	setMark();
	setFrefMark();
	setGrid();
	initializeFittedCurve();
	initvcPoint();
	initscPoint();
	initwingPoint();
	setTable();
	initCounter();

	(void) new QwtPlotMagnifier(this->qwtPlots->canvas());
}

void SingleTab::setCurve(QwtPlotCurve *curvep, char symbolstyle, char color)
{
	QwtSymbol::Style style;
	if (symbolstyle == 'd')
		style = QwtSymbol::DTriangle;
	else if (symbolstyle == 'u')
		style = QwtSymbol::UTriangle;
	else if (symbolstyle == 'c')
		style = QwtSymbol::Cross;
	else
		style = QwtSymbol::XCross;

	curvep->setStyle(QwtPlotCurve::Dots);

	//style:报价点形状, qbrush项:形状内颜色, qpen:描边颜色, qsize:符号大小
	//QColor:R,G,B,alpha , 透明度0-255
	int size = 12;
	int innertransparent = 127;
	QColor colorstyle;
	if (color == 'r')
		curvep->setSymbol(new QwtSymbol(style, QBrush(QColor(185, 79, 94, innertransparent)), QPen(QColor(185, 79, 94, 255), 1, Qt::SolidLine, Qt::RoundCap), QSize(size, size)));
	else if (color == 'b')
		curvep->setSymbol(new QwtSymbol(style, QBrush(QColor(98, 97, 142, innertransparent)), QPen(QColor(98, 97, 142, 255), 1, Qt::SolidLine, Qt::RoundCap), QSize(size, size)));
	else
		curvep->setSymbol(new QwtSymbol(style, QBrush(QColor(0, 0, 0, innertransparent)), QPen(QColor(0, 0, 0, 255), 1, Qt::SolidLine, Qt::RoundCap), QSize(size, size)));

	curvep->attach(this->qwtPlots);
}

void SingleTab::setMark()
{
	//Fatm的竖线
	mX = new QwtPlotMarker();
	mX->setLabel(QwtText("Fatm"));
	mX->setLabelAlignment(Qt::AlignBottom);
	mX->setLabelOrientation(Qt::Vertical);
	mX->setLineStyle(QwtPlotMarker::VLine);
	mX->setLinePen(QPen(QColor(178, 178, 61), 2, Qt::SolidLine));
	mX->setValue(this->Fatm, 0.0);
	mX->attach(this->qwtPlots);
}

void SingleTab::setFrefMark()
{
	//Fref的竖线
	FrefmX = new QwtPlotMarker();
	FrefmX->setLabel(QwtText("Fref"));
	FrefmX->setLabelAlignment(Qt::AlignBottom);
	FrefmX->setLabelOrientation(Qt::Vertical);
	FrefmX->setLineStyle(QwtPlotMarker::VLine);
	FrefmX->setLinePen(QPen(QColor(0, 106, 89), 2, Qt::SolidLine));
	FrefmX->setValue(this->Fref, 0.0);
	FrefmX->attach(this->qwtPlots);
}

void SingleTab::setGrid()
{
	// grid
	grid = new QwtPlotGrid;
	grid->enableXMin(true);
	grid->enableYMin(true);
	grid->enableX(true);
	grid->enableY(true);
	grid->setMajorPen(Qt::gray, 0, Qt::SolidLine);
	grid->setMinorPen(Qt::gray, 0, Qt::DotLine);
	grid->attach(this->qwtPlots);
}

void SingleTab::initializeFittedCurve()
{
	wingLine = new QwtPlotCurve("Lines");
	wingLine->setCurveAttribute(QwtPlotCurve::Fitted, true);
	wingLine->setPen(QColor(61, 179, 77, 255), 3);
	wingLine->attach(this->qwtPlots);
}

void SingleTab::initializeControlPoints(QwtPlotCurve *&pointcurvep)
{
	pointcurvep = new QwtPlotCurve("Scattered Points");

	itmList.append(pointcurvep);

	pointcurvep->setStyle(QwtPlotCurve::Lines);
	pointcurvep->setSymbol(new QwtSymbol(QwtSymbol::Ellipse, Qt::gray, QColor(Qt::black), QSize(8, 8)));
	pointcurvep->attach(this->qwtPlots);
}

void SingleTab::initvcPoint()
{
	vcPoint = new QwtPlotCurve("Scattered Points");

	itmList.append(vcPoint);

	vcPoint->setStyle(QwtPlotCurve::Dots);
	vcPoint->setSymbol(new QwtSymbol(QwtSymbol::Ellipse, Qt::gray, QColor(Qt::black), QSize(8, 8)));
	vcPoint->attach(this->qwtPlots);

	setvcPoint();
}

void SingleTab::initscPoint()
{
	initializeControlPoints(scPoint);

	setscPoint();
}

void SingleTab::initwingPoint()
{
	initializeControlPoints(_dcPoint);
	initializeControlPoints(_ucPoint);
	initializeControlPoints(_dsmPoint);
	initializeControlPoints(_usmPoint);

	setwingPoint();
}

void SingleTab::initCounter()
{
	this->counterS->setRange(0.0, 4.0);
	this->counterS->setSingleStep(0.0001);
	this->counterS->setValue(this->S);

	this->counterSK->setRange(-10.0, 10.0);
	this->counterSK->setSingleStep(0.01);
	this->counterSK->setValue(this->SK);

	this->counterKT->setRange(-10.0, 16.0);
	this->counterKT->setSingleStep(0.01);
	this->counterKT->setValue(this->KT);
}

void SingleTab::setLine()
{
	//wing线取样数在这里设置
	wingLine->setSamples(getWingSeries(101));
}

void SingleTab::setvcPoint()
{
	QPolygonF points;
	points += QPointF(this->Fref, this->vc);
	vcPoint->setSamples(points);
}

void SingleTab::setscPoint()
{
	QPolygonF points;
	double sticklong = 0.1;
	double F = this->Fref;
	points += QPointF(F - sticklong, this->vc - sticklong*this->sc / F);
	points += QPointF(F + sticklong, this->vc + sticklong*this->sc / F);
	scPoint->setSamples(points);
}

void SingleTab::setwingPoint()
{
	QPolygonF points;
	double x;
	double F = this->Fref;

	x = F*exp(uc);
	points += QPointF(x, getwingValue(x));
	_ucPoint->setSamples(points);

	points.clear();
	x = F*exp(dc);
	points += QPointF(x, getwingValue(x));
	_dcPoint->setSamples(points);

	points.clear();
	x = F*exp(dc*(1.0 + dsm));
	points += QPointF(x, getwingValue(x));
	_dsmPoint->setSamples(points);

	points.clear();
	x = F*exp(uc*(1.0 + usm));
	points += QPointF(x, getwingValue(x));
	_usmPoint->setSamples(points);
}

void SingleTab::setTable()
{
	this->tableParas->setItem(0, 0, new QTableWidgetItem(QString::number(S, 'f', 4)));
	this->tableParas->setItem(1, 0, new QTableWidgetItem(QString::number(vc, 'f', 4)));
	this->tableParas->setItem(2, 0, new QTableWidgetItem(QString::number(sc, 'f', 4)));
	this->tableParas->setItem(3, 0, new QTableWidgetItem(QString::number(pc, 'f', 4)));
	this->tableParas->setItem(4, 0, new QTableWidgetItem(QString::number(cc, 'f', 4)));
	this->tableParas->setItem(5, 0, new QTableWidgetItem(QString::number(dc, 'f', 4)));
	this->tableParas->setItem(6, 0, new QTableWidgetItem(QString::number(uc, 'f', 4)));
	this->tableParas->setItem(7, 0, new QTableWidgetItem(QString::number(dsm, 'f', 4)));
	this->tableParas->setItem(8, 0, new QTableWidgetItem(QString::number(usm, 'f', 4)));
	this->tableParas->setItem(9, 0, new QTableWidgetItem(QString::number(Fatm, 'f', 4)));
	this->tableParas->setItem(10, 0, new QTableWidgetItem(QString::number(Fref, 'f', 4)));
	this->tableParas->setItem(11, 0, new QTableWidgetItem(QString::number(kdown, 'f', 4)));
	this->tableParas->setItem(12, 0, new QTableWidgetItem(QString::number(kup, 'f', 4)));
	this->tableParas->setItem(13, 0, new QTableWidgetItem(QString::number(baseofs, 'f', 4)));
	this->tableParas->resizeColumnsToContents();
}

double SingleTab::getwingValue(double x)
{
	double y;
	double F = this->Fref;
	double lnx = log(x / F);
	if ((lnx <= 0.0) && (lnx > dc))
		y = vc + sc * lnx + pc * lnx * lnx;
	else if ((lnx > 0.0) && (lnx <= uc))
		y = vc + sc * lnx + cc * lnx * lnx;
	else if ((lnx <= dc) && (lnx > dc*(1.0 + dsm)))
		y = vc - (1.0 + 1.0 / dsm)*pc * dc*dc - (sc - kdown)* dc / (2.0*dsm) + ((1.0 + 1.0 / dsm)*(2.0*pc * dc + sc) - kdown / dsm)*lnx - (pc / dsm + (sc - kdown) / (2.0*dc*dsm))*lnx*lnx;
	else if (lnx <= dc*(1.0 + dsm))
		y = vc + dc*(2.0 + dsm)*(sc - kdown)*0.5 + (1.0 + dsm)*pc * dc*dc + kdown*lnx;
	else if ((lnx > uc) && (lnx <= uc*(1.0 + usm)))
		y = vc - (1.0 + 1.0 / usm)*cc * uc*uc - (sc - kup) * uc / (2.0*usm) + ((1.0 + 1.0 / usm)*(2.0*cc * uc + sc) - kup / usm)*lnx - (cc / usm + (sc - kup) / (2.0*uc*usm))*lnx*lnx;
	else if (lnx > uc*(1.0 + usm))
		y = vc + uc*(2.0 + usm)*(sc - kup)*0.5 + (1.0 + usm)*cc * uc*uc + kup*lnx;

	return y;
}

QPolygonF SingleTab::getWingSeries(int pointnum)
{
	double dx = (xmax - xmin) / (pointnum - 1);
	double y;
	QPolygonF points;

	for (double x = xmin; x <= xmax; x += dx)
	{
		y = getwingValue(x);

		if ((y>ymin) && (y<ymax))
			points += QPointF(x, y);
	}

	return points;
}

bool SingleTab::eventFilter(QObject *object, QEvent *event)
{
	if (this->qwtPlots == NULL || object != this->qwtPlots->canvas())
		return false;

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
		select(mouseEvent->pos());
		return true;
	}
	case QEvent::MouseMove:
	{
		const QMouseEvent *mouseEvent = static_cast<QMouseEvent *>(event);
		movep(mouseEvent->pos());
		return true;
	}
	default:
		break;
	}

	return QObject::eventFilter(object, event);
}

// Select the point at a position. If there is no point
// deselect the selected point
void SingleTab::select(const QPoint &pos)
{
	QwtPlotCurve *curve = NULL;
	double dist = 1.0e10;//a very large number
	int index = -1;

	for (QwtPlotItemIterator it = itmList.begin(); it != itmList.end(); ++it)
	{
		QwtPlotCurve *c = static_cast<QwtPlotCurve *>(*it);

		double d;
		int idx = c->closestPoint(pos, &d);
		if (d < dist)
		{
			curve = c;
			index = idx;
			dist = d;
		}
	}

	showCursor(false);
	d_selectedCurve = NULL;
	d_selectedPoint = -1;

	if (curve && dist < 10) // 10 pixels tolerance
	{
		d_selectedCurve = curve;
		d_selectedPoint = index;
		showCursor(true);
	}
}

// Move the selected point
void SingleTab::movep(const QPoint &pos)
{
	double F = this->Fref;
	if (!this->d_selectedCurve)
		return;

	QVector<double> xData(d_selectedCurve->dataSize());
	QVector<double> yData(d_selectedCurve->dataSize());

	double x = this->qwtPlots->invTransform(d_selectedCurve->xAxis(), pos.x());
	double y = this->qwtPlots->invTransform(d_selectedCurve->yAxis(), pos.y());

	if (d_selectedCurve == vcPoint)
	{
		QPolygonF points;
		points += QPointF(scPoint->sample(0).x(), scPoint->sample(0).y() + y - this->vc);
		points += QPointF(scPoint->sample(1).x(), scPoint->sample(1).y() + y - this->vc);
		scPoint->setSamples(points);

		this->vc = y;
	}
	else if (d_selectedCurve == scPoint)
	{
		this->sc = (y - this->vc) / (x - F) * F;

		QPolygonF points;
		if (d_selectedPoint == 0)
		{
			if (y<ymax && y>ymin && x<xmax && x>xmin)
				points += QPointF(x, y);

			double x2 = 2.0*F - x;
			double y2 = 2.0*this->vc - y;
			if (y2<ymax && y2>ymin && x2<xmax && x2>xmin)
				points += QPointF(x2, y2);
		}
		else if (d_selectedPoint == 1)
		{
			double x2 = 2.0*F - x;
			double y2 = 2.0*this->vc - y;
			if (y2<ymax && y2>ymin && x2<xmax && x2>xmin)
				points += QPointF(x2, y2);

			if (y<ymax && y>ymin && x<xmax && x>xmin)
				points += QPointF(x, y);
		}
		scPoint->setSamples(points);
	}
	else if (d_selectedCurve == _dcPoint)
	{
		this->dc = log(x / F);

		QPolygonF points;
		double y = getwingValue(x);
		if (y<ymax && y>ymin && x<xmax && x>xmin)
			points += QPointF(x, y);
		_dcPoint->setSamples(points);
	}
	else if (d_selectedCurve == _ucPoint)
	{
		this->uc = log(x / F);

		QPolygonF points;
		double y = getwingValue(x);
		if (y<ymax && y>ymin && x<xmax && x>xmin)
			points += QPointF(x, y);
		_ucPoint->setSamples(points);
	}
	else if (d_selectedCurve == _usmPoint)
	{
		this->usm = log(x / F) / this->uc - 1.0;

		QPolygonF points;
		double y = getwingValue(x);
		if (y<ymax && y>ymin && x<xmax && x>xmin)
			points += QPointF(x, y);
		_usmPoint->setSamples(points);
	}
	else if (d_selectedCurve == _dsmPoint)
	{
		this->dsm = log(x / F) / this->dc - 1.0;

		QPolygonF points;
		double y = getwingValue(x);
		if (y<ymax && y>ymin && x<xmax && x>xmin)
			points += QPointF(x, y);
		_dsmPoint->setSamples(points);
	}

	setvcPoint();
	setwingPoint();
	setLine();

	//更新理论价表格
	//getPtheo();

	setTable();

	/*
	Enable QwtPlotCanvas::ImmediatePaint, so that the canvas has been
	updated before we paint the cursor on it.
	*/
	QwtPlotCanvas *plotCanvas = qobject_cast<QwtPlotCanvas *>(this->qwtPlots->canvas());

	plotCanvas->setPaintAttribute(QwtPlotCanvas::ImmediatePaint, true);
	this->qwtPlots->replot();
	plotCanvas->setPaintAttribute(QwtPlotCanvas::ImmediatePaint, false);

	showCursor(true);

	//如果已设定自动拟合wing，则每次改变相关参数要推送新参数给主窗口
	if (this->autofitwing == true)
		pushfitWing();
}

// Hightlight the selected point
void SingleTab::showCursor(bool showIt)
{
	if (!d_selectedCurve)
		return;

	QwtSymbol *symbol = const_cast<QwtSymbol *>(d_selectedCurve->symbol());

	const QBrush brush = symbol->brush();
	if (showIt)
		symbol->setBrush(symbol->brush().color().dark(180));

	QwtPlotDirectPainter directPainter;
	directPainter.drawSeries(d_selectedCurve, d_selectedPoint, d_selectedPoint);

	if (showIt)
		symbol->setBrush(brush); // reset brush
}

void SingleTab::plot(int seriescode, QVector<QPointF> points)
{
	this->curve[seriescode]->setSamples(points);

	this->qwtPlots->setAxisAutoScale(QwtPlot::yLeft, true);
	this->qwtPlots->replot();
	this->qwtPlots->setAxisAutoScale(QwtPlot::yLeft, false);

	this->ymin = this->qwtPlots->axisScaleDiv(this->qwtPlots->yLeft).lowerBound();
	this->ymax = this->qwtPlots->axisScaleDiv(this->qwtPlots->yLeft).upperBound();

	if (axisfixflag == false)
	{
		this->qwtPlots->setAxisAutoScale(QwtPlot::xBottom, false);
		axisfixflag = true;
		this->xmin = this->qwtPlots->axisScaleDiv(this->qwtPlots->xBottom).lowerBound();
		this->xmax = this->qwtPlots->axisScaleDiv(this->qwtPlots->xBottom).upperBound();
	}

	//更新理论价表格中的X
	if (this->Xseriesflag == false)
	{
		Xseries.clear();
		auto p_it = points.cbegin();
		while (p_it != points.cend())
		{
			Xseries << p_it->x();
			p_it++;
		}
		std::sort(Xseries.begin(), Xseries.end());

		this->Xseriesflag = true;
	}
}

void DiagAllInOne::plot(int tabcode, int seriescode, QVector<QPointF> points)
{
	this->singleTab[tabcode]->plot(seriescode, points);
}

void SingleTab::fitplot(QVector<double> para)
{
	this->S = para.at(0);
	this->vc = para.at(1);
	this->sc = para.at(2);
	this->pc = para.at(3);
	this->cc = para.at(4);
	this->dc = para.at(5);
	this->uc = para.at(6);
	this->dsm = para.at(7);
	this->usm = para.at(8);
	this->SK = para.at(9);
	this->KT = para.at(10);
	this->Fatm = para.at(11);
	this->Fref = para.at(12);
	this->kdown = para.at(13);
	this->kup = para.at(14);
	this->baseofs = this->S - para.at(15);
	this->r = para.at(16);
	this->T = para.at(17);

	setLine();

	//更新理论价表格
	//getPtheo();

	mX->setXValue(this->Fatm);
	FrefmX->setXValue(this->Fref);
	setvcPoint();
	setwingPoint();
	//本函数只由主窗口激发，设定主窗口fitSflag
	this->autofitSflag = true;
	this->counterS->setValue(this->S);//注意：会触发fitS
	this->counterSK->setValue(this->SK);
	this->counterKT->setValue(this->KT);

	setscPoint();

	setTable();

	this->qwtPlots->replot();
}

void DiagAllInOne::fitplot(int tabcode, QVector<double> para)
{
	this->singleTab[tabcode]->fitplot(para);
}

void SingleTab::pushfitWing()
{
	QVector<double> para;
	para << this->dc << this->uc << this->dsm << this->usm;
	this->FatherDiag->pushfitWing(this->tabcode, para);
}

void DiagAllInOne::pushfitWing(int tabcode, QVector<double> para)
{
	emit fitSig(tabcode, para);
}

void SingleTab::pushfitS()
{
	this->FatherDiag->pushfitS(this->tabcode);
}

void DiagAllInOne::pushfitS(int tabcode)
{
	emit fitSSig(tabcode);
}

void SingleTab::setS(double S)
{
	//如果fitS请求来自主窗口发射的信号，不再把值改变反馈给主窗口
	if (autofitSflag == false)
		this->FatherDiag->setS(this->tabcode, S);
	else
		autofitSflag = false;
}

void DiagAllInOne::setS(int tabcode, double S)
{
	emit setSSig(tabcode, S);
}

void SingleTab::setSK(double SK)
{
	this->FatherDiag->setSK(this->tabcode, SK);
}

void DiagAllInOne::setSK(int tabcode, double SK)
{
	emit setSKSig(tabcode, SK);
}

void SingleTab::setKT(double KT)
{
	this->FatherDiag->setKT(this->tabcode, KT);
}

void DiagAllInOne::setKT(int tabcode, double KT)
{
	emit setKTSig(tabcode, KT);
}

void SingleTab::setautoFref()
{
	this->FatherDiag->setautoFref(this->tabcode);
}

void DiagAllInOne::setautoFref(int tabcode)
{
	emit setautoFrefSig(tabcode);
}

void SingleTab::changefitScond()
{
	if (this->checkAutoFitBaseOffSet->isChecked())
		this->autofitS = true;
	else
	{
		this->autofitS = false;

		//如果已设定自动拟合wing则取消自动拟合wing
		if (this->autofitwing == true)
		{
			this->checkAutoFitWing->setChecked(false);
			changefitwingcond();
		}
	}

	this->FatherDiag->changefitScond(this->tabcode, this->autofitS);
}

void DiagAllInOne::changefitScond(int tabcode, bool autofitS)
{
	emit regautofitScond(tabcode, autofitS);
}

void SingleTab::changefitwingcond()
{
	if (this->checkAutoFitWing->isChecked())
	{
		this->autofitwing = true;
		//目前逻辑设定自动拟合wing就会自动拟合S
		this->checkAutoFitBaseOffSet->setChecked(true);
	}
	else
	{
		this->autofitwing = false;
		//当不再自动拟合wing时恢复自动拟合S checkbox状态
		this->checkAutoFitBaseOffSet->setChecked(this->autofitS);
	}

	this->FatherDiag->changefitwingcond(this->tabcode, this->autofitwing);
}

void DiagAllInOne::changefitwingcond(int tabcode, bool autofitwing)
{
	emit regautofitwingcond(tabcode, autofitwing);
}

void SingleTab::changefitmethodcond()
{
	if (this->checkFitMethod->isChecked())
	{
		this->fitmethod = true;
		this->checkFitMethod->setText("Jacobi拟合");
	}
	else
	{
		this->fitmethod = false;
		this->checkFitMethod->setText("二次型求导拟合");
	}

	this->FatherDiag->changefitmethodcond(this->tabcode, this->fitmethod);
}

void DiagAllInOne::changefitmethodcond(int tabcode, bool fitmethod)
{
	emit regfitmethod(tabcode, fitmethod);
}

DiagAllInOne::DiagAllInOne(QWidget *parent)
	: QDialog(parent)
{
	ui.setupUi(this);

	//标签页组件设定
	tabAllTab = new QTabWidget(this);

	for (int tabcode = 0; tabcode < TABNUM; tabcode++)
		this->tabcond[tabcode] = false;

	//主布局管理器设定
	mainLayout = new QGridLayout();
	mainLayout->addWidget(tabAllTab, 0, 0, 1, 1);

	//窗口设定
	setLayout(mainLayout);
	this->resize(1100, 650);
	this->setWindowTitle("VolatilityMananer");
}

void DiagAllInOne::initTab(int tabcode, QString months, QVector<double> para)
{
	singleTab[tabcode] = new SingleTab(this);
	this->tabcond[tabcode] = true;
	SingleTab *st = singleTab[tabcode];

	st->widgetTab = new QWidget();

	//组件设定
	st->checkAutoFitBaseOffSet = new QCheckBox();
	st->checkAutoFitBaseOffSet->setText("自动拟合基差");
	st->pushFitBaseOffSet = new QPushButton();
	st->pushFitBaseOffSet->setText("基差拟合");
	st->checkAutoFitWing = new QCheckBox();
	st->checkAutoFitWing->setText("自动拟合Wing");
	st->checkFitMethod = new QCheckBox();
	st->checkFitMethod->setText("Jacobi拟合");
	st->pushFitWing = new QPushButton();
	st->pushFitWing->setText("Wing拟合");
	st->pushFindFref = new QPushButton();
	st->pushFindFref->setText("找参考点");
	st->labelChangeS = new QLabel();
	st->labelChangeS->setText("现价调节(含基差)");
	st->counterS = new QwtCounter();
	st->counterS->setRange(0.0, 4.0);
	st->counterS->setSingleStep(0.0001);
	st->labelChangeSK = new QLabel();
	st->labelChangeSK->setText("SK(Skewness, 0.0)");
	st->counterSK = new QwtCounter();
	st->counterSK->setRange(-10.0, 10.0);
	st->counterSK->setSingleStep(0.01);
	st->labelChangeKT = new QLabel();
	st->labelChangeKT->setText("KT(Kurtosis, 3.0)");
	st->counterKT = new QwtCounter();
	st->counterKT->setRange(-10.0, 16.0);
	st->counterKT->setSingleStep(0.01);
	st->tableParas = new QTableWidget();
	st->tableParas->setColumnCount(1);
	st->tableParas->setRowCount(14);
	QStringList headers;
	headers << "S" << "vc" << "sc" << "pc" << "cc" << "dc" << "uc" << "dsm" << "usm" << "_futureATMPrice" << "_futureReferencePrice" << "k_d" << "k_u" << "b-ofs";
	st->tableParas->setVerticalHeaderLabels(headers);
	st->qwtPlots = new QwtPlot();

	//标签页布局管理器设定
	st->tabLayout = new QGridLayout();
	st->tabLayout->addWidget(st->checkAutoFitBaseOffSet, 0, 0, 1, 1);
	st->tabLayout->addWidget(st->pushFitBaseOffSet, 1, 0, 1, 1);
	st->tabLayout->addWidget(st->checkAutoFitWing, 2, 0, 1, 1);
	st->tabLayout->addWidget(st->checkFitMethod, 3, 0, 1, 1);
	st->tabLayout->addWidget(st->pushFitWing, 4, 0, 1, 1);
	st->tabLayout->addWidget(st->pushFindFref, 5, 0, 1, 1);
	st->tabLayout->addWidget(st->labelChangeS, 6, 0, 1, 1);
	st->tabLayout->addWidget(st->counterS, 7, 0, 1, 1);
	st->tabLayout->addWidget(st->labelChangeSK, 8, 0, 1, 1);
	st->tabLayout->addWidget(st->counterSK, 9, 0, 1, 1);
	st->tabLayout->addWidget(st->labelChangeKT, 10, 0, 1, 1);
	st->tabLayout->addWidget(st->counterKT, 11, 0, 1, 1);
	st->tabLayout->addWidget(st->tableParas, 12, 0, 1, 1);
	st->tabLayout->addWidget(st->qwtPlots, 0, 1, 13, 1);

	st->tabLayout->setRowStretch(0, 1);
	st->tabLayout->setRowStretch(1, 1);
	st->tabLayout->setRowStretch(2, 1);
	st->tabLayout->setRowStretch(3, 1);
	st->tabLayout->setRowStretch(4, 1);
	st->tabLayout->setRowStretch(5, 1);
	st->tabLayout->setRowStretch(6, 1);
	st->tabLayout->setRowStretch(7, 1);
	st->tabLayout->setRowStretch(8, 1);
	st->tabLayout->setRowStretch(9, 1);
	st->tabLayout->setRowStretch(10, 1);
	st->tabLayout->setRowStretch(11, 1);
	st->tabLayout->setRowStretch(12, 15);
	st->tabLayout->setColumnStretch(0, 1);
	st->tabLayout->setColumnStretch(1, 12);

	//标签页设定
	st->widgetTab->setLayout(st->tabLayout);
	tabAllTab->addTab(st->widgetTab, months);
	st->setthis(tabcode, para);
}
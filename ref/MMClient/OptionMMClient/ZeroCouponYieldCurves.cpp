#include "ZeroCouponYieldCurves.h"

#include <QMenu>
#include <QHeaderView>
#include <QTabWidget>
#include <QMessageBox>
#include <QWT\qwt_plot_canvas.h>
#include <QWT\qwt_plot_grid.h>
#include <QWT\qwt_symbol.h>

using namespace std;

ZeroCouponYieldCurvesDialog::ZeroCouponYieldCurvesDialog(QWidget *parent)
	:QDialog(parent)
{
	ui.setupUi(this);
	setWindowFlags(Qt::Dialog | Qt::WindowMinimizeButtonHint | Qt::WindowMaximizeButtonHint | Qt::WindowCloseButtonHint);
	createActionPushButton();
	createActionPushButtonOfTable();
	setThis();
}

void ZeroCouponYieldCurvesDialog::setThis()
{
	_yieldCurveList = new QListView(this);
	_yieldCurveDataTab = new QTabWidget(this);

	_mainHLayout = new QHBoxLayout();

	_leftVLayout = new QVBoxLayout();
	_leftVLayout->addWidget(_actionButton, 1);
	_leftVLayout->addWidget(_yieldCurveList, 1);

	_mainHLayout->addLayout(_leftVLayout, 2);
	_mainHLayout->addWidget(_yieldCurveDataTab, 5);

	setLayout(_mainHLayout);

	setTab();
	setList();
	setGraph();
	setTable();

	resize(571, 300);

	setWindowTitle("Zero coupon yield curves");

	connect(_actionVector[(int)YieldCurveActionIndex::ADD_NEW_YIELD_CURVE], SIGNAL(triggered()), this, SLOT(doAddYieldCurve()));
	connect(_actionVector[(int)YieldCurveActionIndex::CHANGE_CONDITION_OF_YIELD_CURVE], SIGNAL(triggered()), this, SLOT(onChangeConditionOfYieldCurve()));

	connect(_actionVectorOfTable[(int)YieldCurvePointActionIndex::DELETE_YIELD_CURVE_POINT], SIGNAL(triggered()), this, SLOT(doDeleteYieldCurvePoint()));
	connect(_actionVectorOfTable[(int)YieldCurvePointActionIndex::ADD_NEW_YIELD_CURVE_POINT], SIGNAL(triggered()), this, SLOT(onAddRatePoint()));

	connect(_applyButton, SIGNAL(clicked()), this, SLOT(onApplyButtonClicked()));
	connect(_revertButton, SIGNAL(clicked()), this, SLOT(onRevertButtonClicked()));

	connect(_yieldCurveList->selectionModel(), SIGNAL(selectionChanged(QItemSelection, QItemSelection)), this, SLOT(onSelectionChanged(QItemSelection)));

	connect(this, SIGNAL(callAddYieldCurve()), this, SLOT(doAddYieldCurve()));
}

void ZeroCouponYieldCurvesDialog::setTab()
{
	_yieldCurvePointsTable = new QTableView(this);
	auto& _model = ZeroCouponYieldCurveDataModel::getInstance();
	_yieldCurvePointsTable->setModel(&_model);
	_model.setParentDialog(this);
	_yieldCurvePointsTable->setSelectionMode(QAbstractItemView::SingleSelection);
	_yieldCurvePointsTable->setSelectionBehavior(QAbstractItemView::SelectionBehavior::SelectRows);
	
	_rightBottomHLayout = new QHBoxLayout();
	_revertButton = new QPushButton();
	_revertButton->setText("Revert");
	_applyButton = new QPushButton();
	_applyButton->setText("Apply");
	_rightBottomHLayout->addStretch(1);
	_rightBottomHLayout->addWidget(_revertButton, 1);
	_rightBottomHLayout->addWidget(_applyButton, 1);
	_rightBottomHLayout->addStretch(1);
	
	_rightVLayout = new QVBoxLayout();
	_rightVLayout->addWidget(_yieldCurvePointsTable, 1);
	_rightVLayout->addWidget(_actionButtonOfTable, 1);
	_rightVLayout->addLayout(_rightBottomHLayout, 1);

	_tableTab = new QTabWidget();
	_tableTab->setLayout(_rightVLayout);
	_yieldCurveDataTab->addTab(_tableTab, "Rate table");

	_yieldCurvePointsGraph = new QwtPlot(this);
	_yieldCurveDataTab->addTab(_yieldCurvePointsGraph, "Graph");
}

void ZeroCouponYieldCurvesDialog::setList()
{
	auto& _model = ZeroCouponYieldCurveListModel::getInstance();
	_yieldCurveList->setModel(&_model);
}

void ZeroCouponYieldCurvesDialog::setTable()
{
	_yieldCurvePointsTable->horizontalHeader()->setStretchLastSection(true);
	_yieldCurvePointsTable->resizeColumnToContents(0);
	_yieldCurvePointsTable->resizeColumnToContents(3);
	_yieldCurvePointsTable->verticalHeader()->setDefaultSectionSize(25);
}

void ZeroCouponYieldCurvesDialog::setGraph()
{
	_yieldCurvePointsGraph->canvas()->setStyleSheet(
		"border: 1px solid Gray;"
		"background-color: rgb(242, 236, 225);");
	_yieldCurvePointsGraph->setAxisAutoScale(QwtPlot::xBottom, true);
	_yieldCurvePointsGraph->setAxisAutoScale(QwtPlot::yLeft, true);

	auto grid = new QwtPlotGrid();
	grid->enableXMin(true);
	grid->enableYMin(true);
	grid->enableX(true);
	grid->enableY(true);
	grid->setMajorPen(Qt::gray, 0, Qt::SolidLine);
	grid->setMinorPen(Qt::gray, 0, Qt::DotLine);
	grid->attach(_yieldCurvePointsGraph);

	_yieldCurvePlot = new QwtPlotCurve("Lines");
	_yieldCurvePlot->setCurveAttribute(QwtPlotCurve::Fitted, true);
	_yieldCurvePlot->setPen(QColor(61, 179, 77, 255), 3);
	_yieldCurvePlot->attach(_yieldCurvePointsGraph);

	_yieldCurvePointsPlot = new QwtPlotCurve("Scattered Points");
	_yieldCurvePointsPlot->setStyle(QwtPlotCurve::Dots);
	_yieldCurvePointsPlot->setSymbol(new QwtSymbol(QwtSymbol::Ellipse, Qt::gray, QColor(Qt::black), QSize(8, 8)));
	_yieldCurvePointsPlot->attach(_yieldCurvePointsGraph);

	refreshLine();
}

void ZeroCouponYieldCurvesDialog::refreshLine()
{
	auto& ins = ZeroCouponYieldCurveDataModel::getInstance();
	double maxrate = ins.DEFAULT_RATE;
	if (ins.displayCurveNum<0 || ins.displayCurveNum>ins.getCurvesNum())
	{
		QPolygonF points;
		for (int i = 0; i < 365; ++i)
		{
			points += QPointF(i, ins.DEFAULT_RATE);
		}
		_yieldCurvePlot->setSamples(points);
	}
	else
	{
		auto& curveData = ins.yieldcurveClasses[ins.displayCurveNum];
		QPolygonF linepoints;
		for (int i = 0; i < 365; ++i)
		{
			linepoints += QPointF(i, curveData.getR(i));
		}
		_yieldCurvePlot->setSamples(linepoints);

		QPolygonF ratepoints;
		for (auto& point : curveData.yieldcurve)
		{
			ratepoints += QPointF(point.dayT, point.rate);
			maxrate = max(maxrate, point.rate);
		}
		_yieldCurvePointsPlot->setSamples(ratepoints);
	}

	_yieldCurvePointsGraph->setAxisScale(QwtPlot::yLeft, 0.0, 1.5*maxrate);

	auto plotCanvas = (QwtPlotCanvas*)_yieldCurvePointsGraph->canvas();
	plotCanvas->setPaintAttribute(QwtPlotCanvas::ImmediatePaint, true);
	_yieldCurvePointsGraph->replot();
	plotCanvas->setPaintAttribute(QwtPlotCanvas::ImmediatePaint, false);
}

void ZeroCouponYieldCurvesDialog::createActionPushButton()
{
	auto actionMenu = new QMenu(this);
	for (auto actionName : _actionNames)
	{
		auto action = new QAction(actionName, actionMenu);
		_actionVector.push_back(action);
		actionMenu->addAction(action);
	}
	_actionButton = new QPushButton("Yield curve actions", this);
	_actionButton->setMenu(actionMenu);
	_actionButton->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
}

void ZeroCouponYieldCurvesDialog::createActionPushButtonOfTable()
{
	auto actionMenuOfTable = new QMenu(this);
	for (auto actionName : _actionNamesOfTable)
	{
		auto action = new QAction(actionName, actionMenuOfTable);
		_actionVectorOfTable.push_back(action);
		actionMenuOfTable->addAction(action);
	}
	_actionButtonOfTable = new QPushButton("Rate actions", this);
	_actionButtonOfTable->setMenu(actionMenuOfTable);
	_actionButtonOfTable->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
}

void ZeroCouponYieldCurvesDialog::doAddYieldCurve()
{
	auto& ins = ZeroCouponYieldCurveDataModel::getInstance();
	auto& listIns = ZeroCouponYieldCurveListModel::getInstance();
	
	if (ins.addYieldCurve())
	{
		setSelectionRow(ins.displayCurveNum);
		refreshLine();
	}
}

void ZeroCouponYieldCurvesDialog::setSelectionRow(int row)
{
	auto& listIns = ZeroCouponYieldCurveListModel::getInstance();
	QModelIndex index = listIns.index(row);
	_yieldCurveList->setCurrentIndex(index);
}

void ZeroCouponYieldCurvesDialog::doDeleteYieldCurvePoint()
{
	int row = _yieldCurvePointsTable->selectionModel()->currentIndex().row();
	ZeroCouponYieldCurveDataModel::getInstance().deleteRatePoint(row);
	refreshLine();
}

void ZeroCouponYieldCurvesDialog::onApplyButtonClicked()
{
	ZeroCouponYieldCurveDataModel::getInstance().applyChange();
	refreshLine();
}

void ZeroCouponYieldCurvesDialog::onRevertButtonClicked()
{
	ZeroCouponYieldCurveDataModel::getInstance().revertChange();
	refreshLine();
}

void ZeroCouponYieldCurvesDialog::onChangeConditionOfYieldCurve()
{
	ZeroCouponYieldCurveDataModel::getInstance().changeConditionOfYieldCurve();
	refreshLine();
}

void ZeroCouponYieldCurvesDialog::onAddRatePoint()
{
	ZeroCouponYieldCurveDataModel::getInstance().addRatePoint();
	refreshLine();
}

void ZeroCouponYieldCurvesDialog::onSelectionChanged(const QItemSelection& selection)
{
	int row = selection.indexes()[0].row();
	auto& ins = ZeroCouponYieldCurveDataModel::getInstance();
	ins.renewDisplayCurve(row);
	refreshLine();
}

//void ZeroCouponYieldCurvesDialog::doRefreshYieldCurve()
//{
//	ZeroCouponYieldCurveDataModel::getInstance().refreshYieldCurves();
//	refreshLine();
//}
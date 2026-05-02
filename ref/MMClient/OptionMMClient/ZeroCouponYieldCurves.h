#pragma once

#include <QDialog>
#include <QTabWidget>
#include <QTableView>
#include <QGridLayout>
#include <QPushButton>
#include <QListView>
#include <QWT\qwt_plot.h>
#include <QWT\qwt_plot_curve.h>
#include "ui_ZeroCouponYieldCurvesDialog.h"

#include "ZeroCouponYieldCurveData.h"

enum class YieldCurveActionIndex
{
	//REFRESH_YIELD_CURVES,
	ADD_NEW_YIELD_CURVE,
	CHANGE_CONDITION_OF_YIELD_CURVE,
};

enum class YieldCurvePointActionIndex
{
	ADD_NEW_YIELD_CURVE_POINT,
	DELETE_YIELD_CURVE_POINT,
};

class ZeroCouponYieldCurvesDialog :public QDialog
{
	Q_OBJECT

public:
	ZeroCouponYieldCurvesDialog(QWidget *parent = Q_NULLPTR);
	~ZeroCouponYieldCurvesDialog() {};

	void refreshLine();
	void setSelectionRow(int row);

private:
	Ui::ZeroCouponYieldCurvesDialogClass ui;

	QTableView* _yieldCurvePointsTable;
	QwtPlot* _yieldCurvePointsGraph;
	QwtPlotCurve* _yieldCurvePlot;
	QwtPlotCurve* _yieldCurvePointsPlot;

	QListView* _yieldCurveList;
	QTabWidget* _yieldCurveDataTab;
	QTabWidget* _tableTab;

	QVBoxLayout* _leftVLayout;
	QHBoxLayout* _rightBottomHLayout;
	QVBoxLayout* _rightVLayout;
	QHBoxLayout* _mainHLayout;

	void setThis();
	void setList();
	void setTab();
	void setTable();
	void setGraph();

signals:
	void callAddYieldCurve();

public slots:
	void doDeleteYieldCurvePoint();
	void doAddYieldCurve();
	//void doRefreshYieldCurve();
	void onApplyButtonClicked();
	void onRevertButtonClicked();
	void onSelectionChanged(const QItemSelection& selection);
	void onChangeConditionOfYieldCurve();
	void onAddRatePoint();

private:
	void createActionPushButton();
	void createActionPushButtonOfTable();

	QPushButton *_actionButton;
	QPushButton *_actionButtonOfTable;
	QVector<QAction*> _actionVector;
	QVector<QAction*> _actionVectorOfTable;
	QPushButton *_revertButton;
	QPushButton *_applyButton;

	QVector<QString> _actionNames
	{
		//"Refresh yield curves",
		"Add new yield curve",
		"Change availability of yield curve"
	};

	QVector<QString> _actionNamesOfTable
	{
		"Add new yield curve point",
		"Delete yield curve point"
	};
};
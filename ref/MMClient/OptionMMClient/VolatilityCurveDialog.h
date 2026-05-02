#pragma once

#include <algorithm>
#include <vector>
#include <QtWidgets\QDialog>

#include "ui_VolatilityCurve.h"
#include <qcheckbox.h>
#include <qevent.h>
#include <qgridlayout.h>
#include <qlabel.h>
#include <qpushbutton.h>
#include <qtablewidget.h>
#include <qtabwidget.h>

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

#define TABNUM 4

class SingleTab;
class DiagAllInOne;

class CurveDataTracker : public QwtPlotPicker
{
public:
	CurveDataTracker(QWidget *canvas, SingleTab *fathertab);
	SingleTab *FatherTab;

public:
	virtual QwtText trackerText(const QPoint &pos) const;
	virtual QRect trackerRect(const QFont &) const;
};

class SingleTab : public QObject
{
	Q_OBJECT

public:
	SingleTab(DiagAllInOne *fatherdiag);

	DiagAllInOne *FatherDiag;

	int tabcode;
	double xmin, xmax, ymin, ymax;
	double S, Fatm, Fref, vc, sc, pc, cc, dc, uc, dsm, usm, kdown, kup, baseofs, r, T;
	double SK, KT;
	bool axisfixflag;
	bool autofitS;
	bool autofitwing;
	bool autofitSflag;
	bool Xseriesflag;
	bool fitmethod;
	QVector<double> Xseries;

	//组件
	QWidget *widgetTab;
	QCheckBox *checkAutoFitBaseOffSet;
	QPushButton *pushFitBaseOffSet;
	QCheckBox *checkAutoFitWing;
	QCheckBox *checkFitMethod;
	QPushButton *pushFitWing;
	QPushButton *pushFindFref;
	QLabel *labelChangeS;
	QwtCounter *counterS;
	QLabel *labelChangeSK;
	QwtCounter *counterSK;
	QLabel *labelChangeKT;
	QwtCounter *counterKT;
	QTableWidget *tableParas;
	QwtPlot *qwtPlots;

	//布局管理器
	QGridLayout *tabLayout;

	//操作
	void setthis(int tabcode, QVector<double> para);
	void initchart();
	void setCurve(QwtPlotCurve *curvep, char symbolstyle, char color);
	void setMark();
	void setFrefMark();
	void setGrid();

	void initializeFittedCurve();
	void initializeControlPoints(QwtPlotCurve *&pointcurvep);
	void initvcPoint();
	void initscPoint();
	void initwingPoint();
	void initCounter();

	void setLine();
	void setvcPoint();
	void setscPoint();
	void setwingPoint();

	void setTable();
	double getwingValue(double x);
	QPolygonF getWingSeries(int pointnum);

	virtual bool eventFilter(QObject *, QEvent *);
	//virtual bool event(QEvent *);

	void select(const QPoint &pos);
	void movep(const QPoint &pos);
	void showCursor(bool showIt);

	QString getPointInfo(const QPoint &pos);

	void plot(int seriescode, QVector<QPointF> points);
	void fitplot(QVector<double> para);

public slots:
	void pushfitWing();
	void pushfitS();
	void setS(double);
	void setSK(double);
	void setKT(double);
	void setautoFref();
	void changefitScond();
	void changefitwingcond();
	void changefitmethodcond();

private:
	QwtPlotCurve *curve[6];
	QwtPlotMarker *mX, *FrefmX;
	QwtPlotGrid *grid;
	QwtPlotCurve *wingLine;
	QwtPlotCurve *vcPoint;
	QwtPlotCurve *scPoint;

	QwtPlotCurve *_ucPoint;
	QwtPlotCurve *_dcPoint;
	QwtPlotCurve *_usmPoint;
	QwtPlotCurve *_dsmPoint;

	QwtPlotItemList itmList;

	QwtPlotCurve *d_selectedCurve;
	int d_selectedPoint;

	CurveDataTracker *picker;
};

class DiagAllInOne : public QDialog
{
	Q_OBJECT

public:
	bool tabcond[TABNUM];
	DiagAllInOne(QWidget *parent = Q_NULLPTR);

	void pushfitWing(int tabcode, QVector<double> para);
	void pushfitS(int tabcode);
	void setS(int tabcode, double S);
	void setSK(int tabcode, double SK);
	void setKT(int tabcode, double KT);
	void setautoFref(int tabcode);
	void changefitScond(int tabcode, bool autofitS);
	void changefitwingcond(int tabcode, bool autofitwing);
	void changefitmethodcond(int tabcode, bool fitmethod);

signals:
	void fitSig(int, QVector<double>);
	void fitSSig(int);
	void setSSig(int, double);
	void setSKSig(int, double);
	void setKTSig(int, double);
	void setautoFrefSig(int);
	void regautofitScond(int, bool);
	void regautofitwingcond(int, bool);
	void regfitmethod(int, bool);

public slots:
	void initTab(int tabcode, QString months, QVector<double> para);
	void plot(int, int, QVector<QPointF>);
	void fitplot(int, QVector<double>);
	
public:
	Ui::VolatilityCurve ui;

	SingleTab *singleTab[TABNUM];

	//组件
	QTabWidget *tabAllTab;

	//布局管理器
	QGridLayout *mainLayout;
};
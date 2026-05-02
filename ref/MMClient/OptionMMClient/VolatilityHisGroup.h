#pragma once

#include <QWidget>
#include <QtCore/QtCore>
#include <QtWidgets/QtWidgets>
#include "VolatilityHisModelPlot.h"
#include <QWT\qwt_plot_textlabel.h>
#include <QWT\qwt_plot_magnifier.h>
#include <QWT\qwt_plot_zoomer.h>
#include <QtConcurrent/QtConcurrent>

class VolatilityHisDataCenter :public QObject
{
	Q_OBJECT
public:
	static VolatilityHisDataCenter& getInstance()
	{
		static VolatilityHisDataCenter instance;
		return instance;
	}

	void loadHisDatas();
	void waitForLoadHisDatas();
	void stopLoading();


	QPolygonF volatilitySnapShot(ExchangeId exchange_, const QString &underlying_, const QString &expiry_, double strike_); 
	QPolygonF impliedVolSnapShot(ExchangeId exchange_, const QString &underlying_, const QString &expiry_, double strike_);
	QPolygonF volatilitySnapShotToday(ExchangeId exchange_, const QString &underlying_, const QString &expiry_, double strike_);
	QPolygonF impliedVolSnapShotToday(ExchangeId exchange_, const QString &underlying_, const QString &expiry_, double strike_);
protected:
	VolatilityHisDataCenter();
	~VolatilityHisDataCenter();
	void doLoadHisDatas(); 
	QFuture<void> _futureLoader;
	bool stopped = false;
	QMap<ExchangeId, QMap<QString, QMap<QString, QMap<double, QPolygonF>>>> _volatilitySnapShotCache;
	QMap<ExchangeId, QMap<QString, QMap<QString, QMap<double, QPolygonF>>>> _volatilityImpliedVolCache;
	QMap<ExchangeId, QMap<QString, QMap<QString, QMap<double, QPolygonF>>>> _volatilitySnapShotCacheToday;
	QMap<ExchangeId, QMap<QString, QMap<QString, QMap<double, QPolygonF>>>> _volatilityImpliedVolCacheToday;	 
};

// 股票及相关标的时间刻度表  
class StockTimeScaleDrawGroup : public QwtScaleDraw
{
public:
	StockTimeScaleDrawGroup() {}
	virtual QwtText label(double time) const
	{
		bool isLast = false;
		if (time <0)
		{
			time += 14400;
			isLast = true;
		}
		double actualTime = time;
		double amSecs = QTime(9, 30).secsTo(QTime(11, 30));
		if (time > amSecs)
		{
			actualTime += QTime(11, 30).secsTo(QTime(13, 0));
		}

		if (0 == ((int)(actualTime + 0.1)) % 60)
		{
			QTime upTime = baseTime.addSecs(static_cast<int>(actualTime));
			if (isLast)
			{
				return "-"+ upTime.toString("hh:mm:ss");
			}
			else {
				return upTime.toString("hh:mm:ss"); 
			}
		}

		return "";
	}
private:
	QTime baseTime = QTime(9, 30);
};

// 期货及相关标的时间刻度表  
class FuturesTimeScaleDrawGroup : public QwtScaleDraw
{
public:
	FuturesTimeScaleDrawGroup() {}
	virtual QwtText label(double time) const
	{
		bool isLast = false;
		if (time < 0)
		{
			time += 62400;
			isLast = true;
		}
		double actualTime = time;
		double am1Secs = QTime(9, 0).secsTo(QTime(10, 15));
		double am2Secs = am1Secs + QTime(10, 30).secsTo(QTime(11, 30));
		double pmSecs = am2Secs + QTime(13, 30).secsTo(QTime(15, 0));
		double midnightSecs = pmSecs + QTime(21, 0).secsTo(QTime(24, 0));
		if (time >=54000)
		{
			// 夜市
			actualTime = time - 54000;
			if (0 == ((int)(actualTime + 0.1)) % 60)
			{
				QTime upTime = QTime(0, 0).addSecs(static_cast<int>(actualTime));
				if (isLast)
				{
					return "-" + upTime.toString("hh:mm:ss");
				}
				else {
					return upTime.toString("hh:mm:ss");
				}
			} 
		}else if (time > 24300)
		{
			// midnightSecs+13500~54000中间是数据空档区，没有数据。 
			return "";
		}
		else {
			if (time > am1Secs)
			{
				actualTime += QTime(10, 15).secsTo(QTime(10, 30));
			}
			if (time > am2Secs)
			{
				actualTime += QTime(11, 30).secsTo(QTime(13, 30));
			}
			if (time > pmSecs)
			{
				actualTime += QTime(15, 0).secsTo(QTime(21, 0));
			}
			if (0 == ((int)(actualTime + 0.1)) % 60)
			{
				QTime upTime = baseTime.addSecs(static_cast<int>(actualTime));
				if (isLast)
				{
					return "-" + upTime.toString("hh:mm:ss");
				}
				else {
					return upTime.toString("hh:mm:ss");
				}
			} 
		} 

		return "";
	}
private:
	QTime baseTime = QTime(9, 0);
};


class VolatilityHisGroupPlot : public QwtPlot
{
	Q_OBJECT
public:
	//baseoffset, volatility
	VolatilityHisGroupPlot(MarketDataHisType type_, ExchangeId exchange_, QString underlying_, QString expiryString_, double strike_ = 0.0, QString strickText_=QString(), QWidget* parent = nullptr);
	//pnl, delta, vega, gamma
	VolatilityHisGroupPlot(MarketDataHisType type_, RiskDataNew::Type riskType_, int portfolioId_, ExchangeId exchange_ = ExchangeId::EXCHANGE_UNINITIALIZED, QString underlying_ = "", QString expiryString_ = "", double strike_ = 0.0, CallPut callPut_ = CallPut::UNINITIALIZED, QWidget* parent = nullptr);

	void initialize();
	void initializeSingleCurve();
	void initializePnlCurves();
	void setGrid(); 
	ExchangeId getExchange() const;
	QString getUnderlying() const;

	QString getExpiry() const; 

	QString getStrikeText() const;

	double getStrike() const;

	void setTheoreticalVolatilityVisible(bool Visible);
	void setMarketVolatilityVisible(bool Visible);

	void setInfoText(const QString& info_);
	void setUseLastTradingDay(bool val) {
		useLastTradingDay = val;
		onUpdate();
	}
public slots:
	void onUpdate();
	void onRescale();

private:
	void initializeInfoLabel();
	QwtPlotCurve* curve = nullptr;
	QwtPlotGrid *grid;
	QwtPlotCurve *hisLine;
	QwtPlotCurve *hisLineMarket; 
	QwtPlotCurve *hisLine2;
	QwtPlotCurve *hisLine3;
	QwtText _title;
	QwtPlotMagnifier* _magnifier;
	QwtPlotZoomer* _zoomer; 
	QwtText *_infoText = Q_NULLPTR;
	QwtPlotTextLabel *_infoLabel = Q_NULLPTR;

	MarketDataHisType _type;
	RiskDataNew::Type _riskType;
	int _portfolioId;
	ExchangeId _exchange;
	QString _underlying;
	QString _expiry;
	double _strike;
	CallPut _callPut;
	QString _strickText;

	bool useLastTradingDay = false;
};

class VolatilityHisGroup;
class QItemWidget : public QWidget
{
	Q_OBJECT

public:
	QItemWidget(int row,int column,QWidget *parent = Q_NULLPTR);
	~QItemWidget();

	virtual void dragEnterEvent(QDragEnterEvent *);
	virtual void dragMoveEvent(QDragMoveEvent *);
	virtual void dropEvent(QDropEvent *); 

	VolatilityHisGroup* hisGroup();

	VolatilityHisGroupPlot* plot();
	void setPlot(
		QString exchange_item
		, QString underlying
		, QString expriy
		, QString strike
		, double _strike);
protected: 
	QWidget* old_widget;
	int row;
	int column;
};
class QVolatilityHisTreeView :public QTreeView
{
	Q_OBJECT
public:
	QVolatilityHisTreeView(QWidget *parent = Q_NULLPTR);
	~QVolatilityHisTreeView();

	virtual void mousePressEvent(QMouseEvent *);
	virtual void mouseMoveEvent(QMouseEvent *);
	virtual void mouseReleaseEvent(QMouseEvent *);
protected:
	void startDrag();
	QStandardItemModel* createTreeModel();
	QStandardItemModel* model;
	QPoint m_startPos;

};

class QDisplayStrikesDialog :public QDialog {

	Q_OBJECT
public:
	QDisplayStrikesDialog(QWidget *parent = Q_NULLPTR);
	~QDisplayStrikesDialog();
protected:
	QTreeView* tree_view;
};

class VolatilityHisGroup : public QWidget
{
	Q_OBJECT

public:
	VolatilityHisGroup(QWidget *parent=Q_NULLPTR);
	~VolatilityHisGroup();


	QVariant  getLayoutData();
	void restoreLayout(const QVariant& layoutdata= QVariant());
private slots:  
	void itemChanged(QStandardItem *item);
	void displayStrikes();
	void onRescale();
	void onDisplayItemTrigger(bool checked = false);
	void onSaveLayout();
	void onStateChanged(int);
	void valueChanged(int);
protected:
	void createDisplayItemPushButton();
	void createActionPushButton();
	void _rebuildPlotWidget();
	QList<VolatilityHisGroupPlot*>  plots();
	QPushButton* _rescaleButton;  
	QWidget* plot_widget;
	QAction* _theoreticalVolatilityAciton;
	QAction* _marketVolatilityAciton;
	QPushButton* _displayItemButton;
	QPushButton* _actionButton;
	QCheckBox* _lastTradingDayCheckBox;
	QSpinBox* row_spinbox;
	QSpinBox* column_spinbox;
	 
	

	QMap<QString,QAction*> _actionMap;
	QDisplayStrikesDialog* _displayStrikesDialog = Q_NULLPTR;
	
 

	QVector<QString> _actionNames
	{
		"Save Layout"
	};


	friend class QItemWidget;
};

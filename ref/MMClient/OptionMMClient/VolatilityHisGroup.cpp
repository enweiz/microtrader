#include "VolatilityHisGroup.h"
#include "OptionPricingUtilities.h"
#include "Functions.h" 
#include "PortfolioDataModel.h" 
#include "OptionPricingUtilities.h"

#include <QEvent>
#include <QMouseEvent>
#include <QWT/qwt_plot_panner.h>
#include <QWT/qwt_legend.h>
#include "QWT/qwt_text_label.h"
#include "QWT/qwt_scale_engine.h"
#include "QWT/qwt_scale_widget.h"


VolatilityHisDataCenter::VolatilityHisDataCenter() {

}

VolatilityHisDataCenter::~VolatilityHisDataCenter() {

}

void VolatilityHisDataCenter::doLoadHisDatas() {
	stopped = false;
	_volatilitySnapShotCache.clear();
	_volatilityImpliedVolCache.clear();

	QDate date = QDate::currentDate();
	if (date.dayOfWeek() == 1)
	{
		date = QDate::fromJulianDay(date.toJulianDay() - 3);
	}
	else {
		date = QDate::fromJulianDay(date.toJulianDay() - 1);
	}

	QString tempDirPath = QCoreApplication::applicationDirPath() + QDir::separator() + "TempData";
	if (!QDir(tempDirPath).exists())
	{
		QDir::current().mkdir(tempDirPath);
	}

	{

		QFile file_snapShot(tr("%1/volatilitySnapShotCache%2.log")
			.arg(tempDirPath).arg(date.toString("yyyyMMdd")));
		if (file_snapShot.open(QIODevice::ReadOnly | QIODevice::Text))
		{
			while (!file_snapShot.atEnd()) {
				if (stopped)
				{
					return;
				}
				QByteArray line = file_snapShot.readLine();
				QString str(line);
				QStringList vals = str.split(",");
				if (vals.size() >= 6)
				{
					ExchangeId exchangeId = (ExchangeId)vals[0].toInt();
					QString underlyingId = vals[1];
					QString expiryDate = vals[2];
					double strike = vals[3].toDouble();
					double time = vals[4].toDouble();
					if (exchangeId == ExchangeId::SSE || exchangeId == ExchangeId::SZSE || exchangeId == ExchangeId::CFFEX) {
						time -= 14400;
					}
					else {
						time -= 62400;
					}
					double theoreticalVolatility = vals[5].toDouble();
					_volatilitySnapShotCache[exchangeId][underlyingId][expiryDate][strike] += QPointF(time, theoreticalVolatility);
				}
				//QCoreApplication::processEvents();
			}
		}

		QFile file_impliedVol(tr("%1/volatilityImpliedVolCache%2.log")
			.arg(tempDirPath).arg(date.toString("yyyyMMdd")));
		if (file_impliedVol.open(QIODevice::ReadOnly | QIODevice::Text))
		{
			while (!file_impliedVol.atEnd()) {
				if (stopped)
				{
					return;
				}

				QByteArray line = file_impliedVol.readLine();
				QString str(line);
				QStringList vals = str.split(",");
				if (vals.size() >= 6)
				{
					ExchangeId exchangeId = (ExchangeId)vals[0].toInt();
					QString underlyingId = vals[1];
					QString expiryDate = vals[2];
					double strike = vals[3].toDouble();
					double time = vals[4].toDouble();
					if (exchangeId == ExchangeId::SSE || exchangeId == ExchangeId::SZSE || exchangeId == ExchangeId::CFFEX) {
						time -= 14400;
					}
					else {
						time -= 62400;
					}
					double impliedVol = vals[5].toDouble();
					_volatilityImpliedVolCache[exchangeId][underlyingId][expiryDate][strike] += QPointF(time, impliedVol);
				}
				//QCoreApplication::processEvents();
			}
		}
	}



	date = QDate::currentDate();
	{

		QFile file_snapShot(tr("%1/volatilitySnapShotCache%2.log")
			.arg(tempDirPath).arg(date.toString("yyyyMMdd")));
		if (file_snapShot.open(QIODevice::ReadOnly | QIODevice::Text))
		{
			while (!file_snapShot.atEnd()) {
				if (stopped)
				{
					return;
				}
				QByteArray line = file_snapShot.readLine();
				QString str(line);
				QStringList vals = str.split(",");
				if (vals.size() >= 6)
				{
					ExchangeId exchangeId = (ExchangeId)vals[0].toInt();
					QString underlyingId = vals[1];
					QString expiryDate = vals[2];
					double strike = vals[3].toDouble();
					double time = vals[4].toDouble();
					double theoreticalVolatility = vals[5].toDouble();
					_volatilitySnapShotCacheToday[exchangeId][underlyingId][expiryDate][strike] += QPointF(time, theoreticalVolatility);
				}
				//QCoreApplication::processEvents();
			}
		}

		QFile file_impliedVol(tr("%1/volatilityImpliedVolCache%2.log")
			.arg(tempDirPath).arg(date.toString("yyyyMMdd")));
		if (file_impliedVol.open(QIODevice::ReadOnly | QIODevice::Text))
		{
			while (!file_impliedVol.atEnd()) {
				if (stopped)
				{
					return;
				}
				QByteArray line = file_impliedVol.readLine();
				QString str(line);
				QStringList vals = str.split(",");
				if (vals.size() >= 6)
				{
					ExchangeId exchangeId = (ExchangeId)vals[0].toInt();
					QString underlyingId = vals[1];
					QString expiryDate = vals[2];
					double strike = vals[3].toDouble();
					double time = vals[4].toDouble();
					double impliedVol = vals[5].toDouble();
					_volatilityImpliedVolCacheToday[exchangeId][underlyingId][expiryDate][strike] += QPointF(time, impliedVol);
				}
				//QCoreApplication::processEvents();
			}
		}
	} 
}

void VolatilityHisDataCenter::stopLoading() {
	stopped = true;
}
void VolatilityHisDataCenter::loadHisDatas() {
	_futureLoader = QtConcurrent::run(this, &VolatilityHisDataCenter::doLoadHisDatas);
}

void VolatilityHisDataCenter::waitForLoadHisDatas() {
	while (!_futureLoader.isFinished())
	{ 
		QCoreApplication::processEvents();
	} 
}
QPolygonF VolatilityHisDataCenter::volatilitySnapShot(ExchangeId exchange_, const QString &underlying_, const QString &expiry_, double strike_)
{
	return _volatilitySnapShotCache[exchange_][underlying_][expiry_][strike_];
}

QPolygonF VolatilityHisDataCenter::impliedVolSnapShot(ExchangeId exchange_, const QString &underlying_, const QString &expiry_, double strike_)
{
	return _volatilityImpliedVolCache[exchange_][underlying_][expiry_][strike_];
}

QPolygonF VolatilityHisDataCenter::volatilitySnapShotToday(ExchangeId exchange_, const QString &underlying_, const QString &expiry_, double strike_)
{
	return _volatilitySnapShotCacheToday[exchange_][underlying_][expiry_][strike_];
}

QPolygonF VolatilityHisDataCenter::impliedVolSnapShotToday(ExchangeId exchange_, const QString &underlying_, const QString &expiry_, double strike_)
{
	return _volatilityImpliedVolCacheToday[exchange_][underlying_][expiry_][strike_];
}
VolatilityHisGroupPlot::VolatilityHisGroupPlot(MarketDataHisType type_, ExchangeId exchange_, QString underlying_, QString expiryString_, double strike_, QString strickText_, QWidget* parent)
	: QwtPlot(parent), _type(type_), _exchange(exchange_), _underlying(underlying_), _expiry(expiryString_), _strike(strike_), _strickText(strickText_)
{
	initialize();
}

VolatilityHisGroupPlot::VolatilityHisGroupPlot(MarketDataHisType type_, RiskDataNew::Type riskType_, int portfolioId_, ExchangeId exchange_, QString underlying_, QString expiryString_, double strike_, CallPut callPut_, QWidget* parent)
	: QwtPlot(parent), _type(type_), _riskType(riskType_), _portfolioId(portfolioId_), _exchange(exchange_), _underlying(underlying_), _expiry(expiryString_), _strike(strike_), _callPut(callPut_)
{
	initialize();
}

void VolatilityHisGroupPlot::initialize()
{
	canvas()->setStyleSheet("border: 1px solid Gray;background-color: rgb(242, 236, 225);");

	setGrid();
	initializeInfoLabel();

	if (_type == MarketDataHisType::PNL)
	{
		initializePnlCurves();
	}
	else
	{
		initializeSingleCurve();
	}

	_magnifier = new QwtPlotMagnifier(this->canvas()); 
// 	_magnifier->setAxisEnabled(Axis::yLeft, false);

	_zoomer = new QwtPlotZoomer(this->canvas());
	_zoomer->setMousePattern(QwtEventPattern::MouseSelect2, Qt::RightButton, Qt::ShiftModifier);
	axisScaleEngine(QwtPlot::xBottom)->setAttribute(QwtScaleEngine::Floating, true);
	axisScaleEngine(QwtPlot::yLeft)->setAttribute(QwtScaleEngine::Floating, true);

  	QwtPlotPanner *panner = new QwtPlotPanner(canvas());
	panner->setEnabled(false);

	setAxisAutoScale(QwtPlot::xBottom, true);
	setAxisAutoScale(QwtPlot::yLeft, true);
	//setAxisTitle(QwtPlot::xBottom, "Time");
	if (_type == MarketDataHisType::VOLATILITY)
	{
		//setAxisTitle(QwtPlot::yLeft, "TheoreticalVolatility");

		_title.setText(tr("%1 %2 %3").arg(_underlying).arg(_expiry).arg(_strickText));
		setTitle(_title);
		titleLabel()->installEventFilter(this); 
	}
	else if (_type == MarketDataHisType::BASE_OFFSET)
	{
		setAxisTitle(QwtPlot::yLeft, "Market Implied Base Offset");
	}
	else if (_type == MarketDataHisType::PNL)
	{
		setAxisTitle(QwtPlot::yLeft, "P&L");
	}
	else if (_type == MarketDataHisType::DELTA)
	{
		setAxisTitle(QwtPlot::yLeft, "Delta");
	}
	else if (_type == MarketDataHisType::VEGA)
	{
		setAxisTitle(QwtPlot::yLeft, "Vega");
	}
	else if (_type == MarketDataHisType::GAMMA)
	{
		setAxisTitle(QwtPlot::yLeft, "Gamma");
	}

	QTime basetime;
	if (_exchange == ExchangeId::SSE || _exchange == ExchangeId::SZSE || _exchange == ExchangeId::CFFEX)
	{
		setAxisScaleDraw(QwtPlot::xBottom, new StockTimeScaleDrawGroup());	//设置x轴的刻度绘画  
	}
	else
	{
		setAxisScaleDraw(QwtPlot::xBottom, new FuturesTimeScaleDrawGroup());	//设置x轴的刻度绘画  
	}

	setAxisLabelAlignment(QwtPlot::xBottom, Qt::AlignBottom);

	onUpdate();
}

void VolatilityHisGroupPlot::setGrid()
{
	grid = new QwtPlotGrid;
	grid->enableXMin(true);
	grid->enableYMin(true);
	grid->enableX(true);
	grid->enableY(true);
	grid->setMajorPen(Qt::gray, 0, Qt::SolidLine);
	grid->setMinorPen(Qt::gray, 0, Qt::DotLine);
	grid->attach(this);
}

void VolatilityHisGroupPlot::initializeSingleCurve()
{
	hisLine = new QwtPlotCurve("Lines");
	hisLine->setPen(QColor(61, 179, 77), 2);
	hisLine->attach(this);

	hisLineMarket = new QwtPlotCurve("Market");
	hisLineMarket->setPen(QColor(61, 77, 179), 2);
	hisLineMarket->attach(this);
}

void VolatilityHisGroupPlot::initializePnlCurves()
{
	//hisLine = new QwtPlotCurve("总P&L");
	//hisLine->setPen(QColor(61, 179, 77), 2);
	//hisLine->attach(this);

	hisLine2 = new QwtPlotCurve("持仓P&L");
	hisLine2->setPen(QColor(Qt::blue), 2);
	hisLine2->attach(this);

	hisLine3 = new QwtPlotCurve("交易P&L");
	hisLine3->setPen(QColor(Qt::green), 2);
	hisLine3->attach(this);

	auto legend = new QwtLegend();
	insertLegend(legend, QwtPlot::BottomLegend);
}

void VolatilityHisGroupPlot::onUpdate()
{
	if (_type == MarketDataHisType::VOLATILITY)
	{
		if (useLastTradingDay) {
			auto wingCurveSeries = VolatilityHisDataCenter::getInstance().volatilitySnapShot(_exchange, _underlying, _expiry, _strike);		 
			wingCurveSeries.append(VolatilityHisDataCenter::getInstance().volatilitySnapShotToday(_exchange, _underlying, _expiry, _strike));
			wingCurveSeries.append(InstrumentDataModel::getInstance().volatilitySnapShot(_exchange, _underlying, _expiry, _strike));
			hisLine->setSamples(wingCurveSeries);

			auto marketSeries = VolatilityHisDataCenter::getInstance().impliedVolSnapShot(_exchange, _underlying, _expiry, _strike);
			marketSeries.append(VolatilityHisDataCenter::getInstance().impliedVolSnapShotToday(_exchange, _underlying, _expiry, _strike));
			marketSeries.append(InstrumentDataModel::getInstance().impliedVolSnapShot(_exchange, _underlying, _expiry, _strike));

			if (!marketSeries.empty())
			{
				setInfoText(QString::asprintf("%.2lf%%", marketSeries.back().y()*100));
			}
			else {
				setInfoText("");
			}

			// 剔除点0.03
			QMap<double, double> theroryMap;
			for (QPointF& pt: wingCurveSeries) {
				theroryMap[pt.x()] = pt.y();
			}

			QPolygonF marketSeriesNew;
			for (QPointF& pt : marketSeries)
			{
				if (qAbs(pt.y()- theroryMap[pt.x()])>0.03)
				{
					// 剔除
				}
				else {
					marketSeriesNew.push_back(pt);
				}
			} 
			hisLineMarket->setSamples(marketSeriesNew);
		}
		else {
			auto wingCurveSeries = VolatilityHisDataCenter::getInstance().volatilitySnapShotToday(_exchange, _underlying, _expiry, _strike);
			wingCurveSeries.append(InstrumentDataModel::getInstance().volatilitySnapShot(_exchange, _underlying, _expiry, _strike));
 			hisLine->setSamples(wingCurveSeries);

			auto marketSeries = VolatilityHisDataCenter::getInstance().impliedVolSnapShotToday(_exchange, _underlying, _expiry, _strike);
			marketSeries.append(InstrumentDataModel::getInstance().impliedVolSnapShot(_exchange, _underlying, _expiry, _strike));
			

			if (!marketSeries.empty())
			{
				setInfoText(QString::asprintf("%.2lf%%", marketSeries.back().y() * 100));
			}
			else {
				setInfoText("");
			}

			// 剔除点0.03
			QMap<double, double> theroryMap;
			for (QPointF& pt : wingCurveSeries) {
				theroryMap[pt.x()] = pt.y();
			}

			QPolygonF marketSeriesNew;
			for (QPointF& pt : marketSeries)
			{
				if (qAbs(pt.y() - theroryMap[pt.x()]) > 0.03)
				{
					// 剔除
				}
				else {
					marketSeriesNew.push_back(pt);
				}
			}
			hisLineMarket->setSamples(marketSeriesNew); 
		}
		 
	}
	else if (_type == MarketDataHisType::BASE_OFFSET)
	{
		auto wingCurveSeries = InstrumentDataModel::getInstance().baseOffsetSnapShot(_exchange, _underlying, _expiry);
		if (wingCurveSeries.empty())
		{
			return;
		}
		hisLine->setSamples(wingCurveSeries);
	}
	else if (_type == MarketDataHisType::PNL)
	{
		/*auto theoreticalTradingPnLSeries = RiskSourceModel::getInstance().theoreticalTradingPnLSnapShot(_riskType, _portfolioId, _exchange, _underlying, _expiry, _strike, _callPut);*/
		auto theoreticalPreResetPositionPnLSeries = RiskSourceModel::getInstance().theoreticalPreResetPositionPnLSnapShot(_riskType, _portfolioId, _exchange, _underlying, _expiry, _strike, _callPut);
		auto theoreticalProResetTradingPnLSeries = RiskSourceModel::getInstance().theoreticalProResetTradingPnLSnapShot(_riskType, _portfolioId, _exchange, _underlying, _expiry, _strike, _callPut);

		if (/*theoreticalTradingPnLSeries.empty() || */theoreticalPreResetPositionPnLSeries.empty() || theoreticalProResetTradingPnLSeries.empty())
		{
			return;
		}
		//hisLine->setSamples(theoreticalTradingPnLSeries);
		hisLine2->setSamples(theoreticalPreResetPositionPnLSeries);
		hisLine3->setSamples(theoreticalProResetTradingPnLSeries);
	}
	else if (_type == MarketDataHisType::DELTA)
	{
		auto wingCurveSeries = RiskSourceModel::getInstance().deltaSnapShot(_riskType, _portfolioId, _exchange, _underlying, _expiry, _strike, _callPut);
		if (wingCurveSeries.empty())
		{
			return;
		}
		hisLine->setSamples(wingCurveSeries);
	}
	else if (_type == MarketDataHisType::VEGA)
	{
		auto wingCurveSeries = RiskSourceModel::getInstance().vegaSnapShot(_riskType, _portfolioId, _exchange, _underlying, _expiry, _strike, _callPut);
		if (wingCurveSeries.empty())
		{
			return;
		}
		hisLine->setSamples(wingCurveSeries);
	}
	else if (_type == MarketDataHisType::GAMMA)
	{
		auto wingCurveSeries = RiskSourceModel::getInstance().gammaSnapShot(_riskType, _portfolioId, _exchange, _underlying, _expiry, _strike, _callPut);
		if (wingCurveSeries.empty())
		{
			return;
		}
		hisLine->setSamples(wingCurveSeries);
	}
	replot();
}

void VolatilityHisGroupPlot::onRescale()
{
	setAxisAutoScale(QwtPlot::xBottom, true);
	setAxisAutoScale(QwtPlot::yLeft, true);
	replot();
}

void VolatilityHisGroupPlot::initializeInfoLabel()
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


void VolatilityHisGroupPlot::setInfoText(const QString& info_)
{
	_infoText->setText(info_);
	_infoLabel->setText(*_infoText);
}
double VolatilityHisGroupPlot::getStrike() const
{
	return _strike;
}

QString VolatilityHisGroupPlot::getExpiry() const
{
	return _expiry;
}

QString VolatilityHisGroupPlot::getUnderlying() const
{
	return _underlying;
}

ExchangeId VolatilityHisGroupPlot::getExchange() const {
	return _exchange;
}

QString VolatilityHisGroupPlot::getStrikeText() const {
	return _strickText;
}

void VolatilityHisGroupPlot::setTheoreticalVolatilityVisible(bool Visible) {
	hisLine->setVisible(Visible);
	replot();
}
void VolatilityHisGroupPlot::setMarketVolatilityVisible(bool Visible) {
	hisLineMarket->setVisible(Visible);
	replot();
}

QVolatilityHisTreeView::QVolatilityHisTreeView(QWidget *parent /*= Q_NULLPTR*/)
:QTreeView(parent)
{
	model = createTreeModel();
	setModel(model);
	setEditTriggers(QAbstractItemView::NoEditTriggers);
	setHeaderHidden(true);
	header()->setSectionResizeMode(QHeaderView::ResizeToContents);
	expandToDepth(1);
}
QVolatilityHisTreeView::~QVolatilityHisTreeView() {

}

void QVolatilityHisTreeView::mousePressEvent(QMouseEvent * event) {
	QTreeView::mousePressEvent(event);

	if (event->button() == Qt::LeftButton)
		m_startPos = event->pos();

}
void QVolatilityHisTreeView::mouseMoveEvent(QMouseEvent * event) {
	QTreeView::mouseMoveEvent(event);
	if (event->buttons() & Qt::LeftButton) {
		int distance = (event->pos() - m_startPos).manhattanLength();
		if (distance >= QApplication::startDragDistance())
			startDrag();
	} 
}
void QVolatilityHisTreeView::startDrag() {
	QStandardItem * item = model->itemFromIndex(this->currentIndex());
	if (item == Q_NULLPTR
		|| item->parent() == Q_NULLPTR
		|| item->parent()->parent() == Q_NULLPTR
		|| item->parent()->parent()->parent() == Q_NULLPTR)
	{
		return;
	} 

	QStandardItem * expriy_item = item->parent();
	QStandardItem * underlying_item = expriy_item->parent();
	QStandardItem * exchange_item = underlying_item->parent();

	QMimeData *mimeData = new QMimeData;
	{
		//-jianlong.liu 20190228  change to paramlist
		QByteArray dragdata;
		QDataStream stream(&dragdata, QIODevice::WriteOnly);
		stream << exchange_item->text()
			<< underlying_item->text() 
			<< expriy_item->text()
			<<item->data().toDouble();
		mimeData->setData(tr("VolatilityHis"), dragdata);
	}
	mimeData->setText(item->text());
	QDrag *drag = new QDrag(this);
	drag->setMimeData(mimeData);
	//drag->setPixmap(QPixmap(UI_Util::exePath() + "/Resources/toolicon/" + data.toolicon));
	if (drag->start(Qt::MoveAction) == Qt::MoveAction)
		;

}
void QVolatilityHisTreeView::mouseReleaseEvent(QMouseEvent * e) {
	QTreeView::mouseReleaseEvent(e); 
}

QStandardItemModel* QVolatilityHisTreeView::createTreeModel() {

	QStandardItemModel* model = new QStandardItemModel();
	{
		auto exchanges = InstrumentDataModel::getInstance().getExchanges();
		model->setRowCount(exchanges.size());
		int exchange_index = 0;
		for (auto exchangeId : exchanges) {
			QStandardItem*  exchange_item = new QStandardItem(ExchangeIdText[exchangeId]);
			model->setItem(exchange_index++, exchange_item);

			auto underlyings = InstrumentDataModel::getInstance().getUnderlyingsForExchange(exchangeId);
			for (auto underlying : underlyings) {
				QStandardItem*  underlying_item = new QStandardItem(underlying);
				exchange_item->appendRow(underlying_item);

				auto expirys = InstrumentDataModel::getInstance().getExpiryDateForUnderlying(exchangeId, underlying);
				for (auto expriy : expirys)
				{
					QString strExpry = expriy.toString("yyyy-MM-dd");
					QStandardItem*  expriy_item = new QStandardItem(strExpry);
					underlying_item->appendRow(expriy_item);

					auto pPairInstruments = InstrumentDataModel::getInstance().getInstrumentForExpiry(
						exchangeId, underlying, expriy);

					QMap<QString, double> _strikeMap;
					for (auto pPairInstrument : pPairInstruments)
					{
						double strike = OptionPricingUtilities::getX(*pPairInstrument.first);
						if (pPairInstrument.first->pBaseInstrument.lock())
						{
							_strikeMap[QString::number(strike, 'f', pPairInstrument.first->pBaseInstrument.lock()->numOfDigits)] = strike;
						}
						else
						{
							_strikeMap[QString::number(strike, 'f', pPairInstrument.first->numOfDigits)] = strike;
						}
					}

					for (auto _strike : _strikeMap.keys())
					{
						QStandardItem*  strike_item = new QStandardItem(_strike);
						//strike_item->setCheckable(true);
						strike_item->setData(_strikeMap[_strike]);
						expriy_item->appendRow(strike_item);
					}
				}
			}
		}
	}
	return model;
}
QItemWidget::QItemWidget(int row, int column, QWidget *parent /*= Q_NULLPTR*/) 
	:QWidget(parent), row(row), column(column)
{
	setAcceptDrops(true);
	setMouseTracking(false);
	QVBoxLayout* layout = new QVBoxLayout(this); layout->setMargin(0);
	QGroupBox* group = new QGroupBox();
	layout->addWidget(group);
	{

		QFont font;
		font.setFamily("Microsoft YaHei");
		font.setPointSize(20);
		QLabel* label = new QLabel(tr("%1-%2").arg(row + 1).arg(column + 1));
		label->setFont(font);
		QVBoxLayout* vlayout = new QVBoxLayout(group);
		vlayout->addWidget(label,0,Qt::AlignCenter); 
	} 
	old_widget = group;
	this->setMinimumSize(80, 80);
}
QItemWidget::~QItemWidget() {

}

void QItemWidget::dragEnterEvent(QDragEnterEvent * event)
{
	if (event->mimeData()->hasFormat(tr("VolatilityHis")))
	{
		if (this != event->source())
		{
			event->setDropAction(Qt::MoveAction);
			event->accept();
		}
		else
			event->acceptProposedAction();
	}
	else
	{
		event->ignore();
	}

}
void QItemWidget::dragMoveEvent(QDragMoveEvent * event)
{
	if (event->mimeData()->hasFormat(tr("VolatilityHis")))
	{
		if (this != event->source())
		{
			event->setDropAction(Qt::MoveAction);
			event->accept();
		}
		else
			event->acceptProposedAction();
	}
	else
	{
		event->ignore();
	}
}

void QItemWidget::setPlot(
	QString exchange_item
	, QString underlying
	, QString expriy
	, QString strike
	, double _strike
)
{ 
	auto exchange = ExchangeIdText.key(exchange_item);
	auto _modelPlot = new VolatilityHisGroupPlot(MarketDataHisType::VOLATILITY
		, exchange
		, underlying
		, expriy
		, _strike
		, strike);

	if (qobject_cast<VolatilityHisGroupPlot*>(old_widget) != Q_NULLPTR) {
		VolatilityHisGroupPlot* old_plot = qobject_cast<VolatilityHisGroupPlot*>(old_widget);
		disconnect(&InstrumentDataModel::getInstance()
			, &InstrumentDataModel::timerVolatilityUpdated
			, old_plot, &VolatilityHisGroupPlot::onUpdate);
	}

	layout()->replaceWidget(old_widget, _modelPlot);
	delete old_widget;
	old_widget = _modelPlot;
	VolatilityHisGroup* _hisGroup = hisGroup();
	if (_hisGroup)
	{
		_modelPlot->setTheoreticalVolatilityVisible(_hisGroup->_theoreticalVolatilityAciton->isChecked());
		_modelPlot->setMarketVolatilityVisible(_hisGroup->_marketVolatilityAciton->isChecked());
		_modelPlot->setUseLastTradingDay(_hisGroup->_lastTradingDayCheckBox->isChecked()); 
	}
	connect(&InstrumentDataModel::getInstance()
		, &InstrumentDataModel::timerVolatilityUpdated
		, _modelPlot, &VolatilityHisGroupPlot::onUpdate);
}

void QItemWidget::dropEvent(QDropEvent * event)
{ 
	QByteArray dragdata = event->mimeData()->data("VolatilityHis");
	if (!dragdata.isNull())
	{
		QString exchange_item;
		QString underlying;
		QString expriy;
		QString strike = event->mimeData()->text();
		double _strike=0;

		QDataStream stream(&dragdata, QIODevice::ReadOnly);
		stream >> exchange_item>> underlying>> expriy >> _strike;
		setPlot(exchange_item, underlying, expriy, strike, _strike);
	}
}

VolatilityHisGroupPlot* QItemWidget::plot() {
	return qobject_cast<VolatilityHisGroupPlot*>(old_widget);
}
VolatilityHisGroup* QItemWidget::hisGroup() {
	QObject* _parent = parent();
	while (_parent) {
		if (qobject_cast<VolatilityHisGroup*>(_parent) != Q_NULLPTR) {
			return qobject_cast<VolatilityHisGroup*>(_parent);
		} 
		_parent = _parent->parent();
	}
	return NULL;
}

QDisplayStrikesDialog::QDisplayStrikesDialog(QWidget *parent /*= Q_NULLPTR*/) 
	:QDialog(parent)
{
	setWindowTitle("Display Strikes");
	setWindowFlags(Qt::Dialog | Qt::WindowCloseButtonHint);
	QVBoxLayout* layout = new QVBoxLayout(this);
	tree_view = new QVolatilityHisTreeView();
	layout->addWidget(tree_view);
	resize(200, 450);
}
QDisplayStrikesDialog::~QDisplayStrikesDialog() {

}
VolatilityHisGroup::VolatilityHisGroup(QWidget *parent)
	: QWidget(parent)
{
	setWindowTitle(tr("VolatilityHis Group")); 
	
	//connect(model, SIGNAL(itemChanged(QStandardItem *)), this, SLOT(itemChanged(QStandardItem *)));

	createActionPushButton();
	createDisplayItemPushButton();
	connect(_actionMap[_actionNames[0]], &QAction::triggered, this,
		&VolatilityHisGroup::onSaveLayout);
	plot_widget = new QWidget(); 
	QVBoxLayout* layout = new QVBoxLayout(this);
	{ 
		_rescaleButton = new QPushButton("Rescale", this);

		//QPushButton* clear_button = new QPushButton("Clear");
		QPushButton* button = new QPushButton("Display Strikes");
// 		QMenu* menu = new QMenu();
// 		menu->setMinimumSize(QSize(200,400));
// 		menu->setLayout(new QVBoxLayout());
// 		menu->layout()->setMargin(0);
// 		menu->layout()->addWidget(tree_view);
// 		menu->layout()->addWidget(clear_button);
// 		menu->layout()->setAlignment(clear_button, Qt::AlignLeft| Qt::AlignVCenter);
// 		button->setMenu(menu); 
		_lastTradingDayCheckBox = new QCheckBox("LastTradingDay");
		row_spinbox = new QSpinBox();
		row_spinbox->setMinimum(1);
		row_spinbox->setMaximum(10);
		row_spinbox->setValue(1);

		column_spinbox = new QSpinBox();
		column_spinbox->setMinimum(1);
		column_spinbox->setMaximum(10);
		column_spinbox->setValue(1);

		QHBoxLayout* hlayout = new QHBoxLayout();
		hlayout->addWidget(_actionButton);
		hlayout->addWidget(button);
		hlayout->addWidget(_displayItemButton);
		hlayout->addWidget(_lastTradingDayCheckBox);
		hlayout->addSpacerItem(new QSpacerItem(20, 0));
		hlayout->addWidget(row_spinbox);
		hlayout->addWidget(new QLabel("X"));
		hlayout->addWidget(column_spinbox);
		hlayout->addStretch();
		hlayout->addWidget(_rescaleButton);
		layout->addLayout(hlayout);

		connect(row_spinbox, SIGNAL(valueChanged(int)), this, SLOT(valueChanged(int)));
		connect(column_spinbox, SIGNAL(valueChanged(int)), this, SLOT(valueChanged(int)));
		connect(button, SIGNAL(released()), this, SLOT(displayStrikes()));
		connect(_rescaleButton, SIGNAL(released()), this, SLOT(onRescale()));
		connect(_lastTradingDayCheckBox, SIGNAL(stateChanged(int)), this, SLOT(onStateChanged(int))); 		 
	}
	layout->addWidget(plot_widget, 1);

	QGridLayout* glayout = new QGridLayout(); 
	glayout->addWidget(new QItemWidget(0, 0), 0, 0); 
	plot_widget->setLayout(glayout); 

	this->resize(800, 600);
	restoreLayout();
}

VolatilityHisGroup::~VolatilityHisGroup()
{
}

void VolatilityHisGroup::createActionPushButton()
{
	auto actionMenu = new QMenu(this);
	for (auto actionName : _actionNames)
	{
		auto action = new QAction(actionName, actionMenu);
		_actionMap[actionName] = action;
		actionMenu->addAction(action);
	} 

	_actionButton = new QPushButton("Actions", this);
	_actionButton->setMenu(actionMenu);
	_actionButton->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
}
void VolatilityHisGroup::createDisplayItemPushButton()
{
	auto actionMenu = new QMenu(this); 
	_theoreticalVolatilityAciton = new QAction("TheoreticalVolatility", actionMenu);
	_theoreticalVolatilityAciton->setCheckable(true);
	_theoreticalVolatilityAciton->setChecked(true);
	actionMenu->addAction(_theoreticalVolatilityAciton);
	connect(_theoreticalVolatilityAciton, &QAction::triggered,
		this, &VolatilityHisGroup::onDisplayItemTrigger);


	_marketVolatilityAciton = new QAction("MarketVolatility", actionMenu);
	_marketVolatilityAciton->setCheckable(true);
	_marketVolatilityAciton->setChecked(true);
	actionMenu->addAction(_marketVolatilityAciton);
	connect(_marketVolatilityAciton, &QAction::triggered,
		this, &VolatilityHisGroup::onDisplayItemTrigger);

	_displayItemButton = new QPushButton("Display Items", this);
	_displayItemButton->setMenu(actionMenu);
	_displayItemButton->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
}

void VolatilityHisGroup::onDisplayItemTrigger(bool checked/* = false*/) {
	if (sender() == _theoreticalVolatilityAciton)
	{ 
		_theoreticalVolatilityAciton->setChecked(checked);
		for (VolatilityHisGroupPlot* plot : plots())
		{
			plot->setTheoreticalVolatilityVisible(checked);
		}
	}
	else if (sender() == _marketVolatilityAciton)
	{
		_marketVolatilityAciton->setChecked(checked);
		for (VolatilityHisGroupPlot* plot : plots())
		{
			plot->setMarketVolatilityVisible(checked);
		}
	}
}

QList<VolatilityHisGroupPlot*>  VolatilityHisGroup::plots() {

	QList<VolatilityHisGroupPlot*> _plots;
	QGridLayout* layout = static_cast<QGridLayout*>(plot_widget->layout());
	int row_count = layout->rowCount();
	int col_count = layout->columnCount();
	for (int i = 0; i < row_count; ++i)
	{
		for (int j = 0; j < col_count; ++j) {

			auto item = layout->itemAtPosition(i, j);
			if (item&&item->widget()) {
				if (QItemWidget* item_widget = qobject_cast<QItemWidget*>(item->widget()))
				{
					if (item_widget->plot())
					{
						_plots << item_widget->plot();
					}
				}

			}

		}
	}
	return _plots;

}
void VolatilityHisGroup::onStateChanged(int) {
	bool checked = _lastTradingDayCheckBox->isChecked();
	for (VolatilityHisGroupPlot* plot : plots())
	{
		plot->setUseLastTradingDay(checked); 
	}  

	 

}

void VolatilityHisGroup::itemChanged(QStandardItem *item) {
// 	if (item->isCheckable()) {
// 		auto checkstate = item->checkState();
// 		QStandardItem * expriy_item = item->parent();
// 		QStandardItem * underlying_item = expriy_item->parent();
// 		QStandardItem * exchange_item = underlying_item->parent();
// 		auto exchange = ExchangeIdText.key(exchange_item->text());
// 		QString underlying = underlying_item->text();
// 		QString expriy = expriy_item->text();
// 		double _strike = item->data().toDouble();
// 
// 		VolatilityHisGroupPlot* find_plot = Q_NULLPTR;
// 		for (VolatilityHisGroupPlot* plot : plots)
// 		{
// 			if (plot->getExchange() == exchange
// 				&& plot->getUnderlying() == underlying
// 				&& plot->getExpiry() == expriy
// 				&& qFuzzyCompare(plot->getStrike(), _strike))
// 			{
// 				find_plot = plot;
// 				break;
// 			} 
// 		} 
// 
// 		if (checkstate == Qt::Checked)
// 		{
// 			if (find_plot != Q_NULLPTR)
// 			{
// 				return;
// 			}
// 
// 			auto _modelPlot = new VolatilityHisGroupPlot(MarketDataHisType::VOLATILITY
// 				, exchange
// 				, underlying
// 				, expriy
// 				, _strike
// 				, item->text());
// 			_modelPlot->setTheoreticalVolatilityVisible(_theoreticalVolatilityAciton->isChecked());
// 			_modelPlot->setMarketVolatilityVisible(_marketVolatilityAciton->isChecked());
// 			_modelPlot->setUseLastTradingDay(_lastTradingDayCheckBox->isChecked());  
// 			connect(&InstrumentDataModel::getInstance()
// 				, &InstrumentDataModel::timerVolatilityUpdated
// 				, _modelPlot, &VolatilityHisGroupPlot::onUpdate); 
// 
// 			int findIndex = -1;
// 			for (int i=0;i< plots.size();++i)
// 			{
// 				if (plots.at(i)->getUnderlying() == underlying)
// 				{
// 					findIndex = i;
// 				}else if (findIndex != -1)
// 				{
// 					break;
// 				} 
// 			}
// 
// 			if (findIndex!=-1 && findIndex< plots.size()-1)
// 			{
// 				plots.insert(findIndex+1,_modelPlot); 
// 			}
// 			else 
// 			{
// 				plots.push_back(_modelPlot);
// 			} 
// 
// 		}else if (checkstate == Qt::Unchecked)
// 		{
// 			if (find_plot == Q_NULLPTR)
// 			{
// 				return;
// 			}
// 			plots.removeOne(find_plot); 
// 
// 			disconnect(&InstrumentDataModel::getInstance()
// 				, &InstrumentDataModel::timerVolatilityUpdated
// 				, find_plot, &VolatilityHisGroupPlot::onUpdate);
// 		}
// 		_rebuildPlotWidget();
// 	} 

}

void VolatilityHisGroup::_rebuildPlotWidget() {
	int row		= row_spinbox->value();
	int column  = column_spinbox->value();

	QWidget* old_widget = plot_widget;
	QGridLayout* old_layout = static_cast<QGridLayout*>(old_widget->layout()) ;
	int row_count = old_layout->rowCount();
	int col_count = old_layout->columnCount();
	if (row_count == row
		&& col_count == column)
	{
		return;
	}

	QGridLayout* glayout = new QGridLayout();   
	for (int i = 0; i < row; ++i)
	{
		for (int j = 0; j < column; ++j)
		{
			auto item = old_layout->itemAtPosition(i, j);
			if (item&&item->widget())
			{
				glayout->addWidget(item->widget(), i, j);

			}
			else {
				glayout->addWidget(new QItemWidget(i, j), i, j);

			}
		}
	}

	for (int i = 0; i < row; i++)
	{
		glayout->setRowStretch(i, 1);
	}
	for (int i = 0; i < column; i++)
	{
		glayout->setColumnStretch(i, 1);
	} 

	plot_widget = new QWidget();
	plot_widget->setLayout(glayout); 
	QSize old_size = this->size();
	if (this->isMaximized())
	{
		plot_widget->resize(old_widget->size());
	}
	this->layout()->replaceWidget(old_widget, plot_widget);
	delete old_widget;
	if (!this->isMaximized())
	{
		QSize new_size = this->size();
		if (new_size.width()> old_size.width())
		{
			new_size.setWidth(old_size.width());
		}
		if (new_size.height() > old_size.height())
		{
			new_size.setHeight(old_size.height());
		}
		this->resize(new_size);
	} 
// 
// 
// 	int col_count = (int)qSqrt(plots.size());
// 	if ((int)qSqrt(plots.size() + 1) > col_count)
// 	{
// 		++col_count;
// 	}
// 
// 	if (col_count > 0) {
// 		int row = plots.size() / col_count + (plots.size() % col_count == 0 ? 0 : 1);
// 		if (row > col_count)
// 		{
// 			++col_count;
// 		}
// 	}
// 
// 	QGridLayout* layout = new QGridLayout();
// 
// 	int col = 0;
// 	QString underlying;
// 	int row = 0;
// 	for (int i = 0; i < plots.size(); ++i) {
// 		if (i == 0)
// 		{
// 			underlying = plots[i]->getUnderlying();
// 		}else if (underlying != plots[i]->getUnderlying())
// 		{
// 			++row;
// 			underlying = plots[i]->getUnderlying();
// 			col = 0;
// 		}
// 		else {
// 			++col;
// 		} 
// 		layout->addWidget(plots[i], row, col);
// 	}
// 
// 
// 	QWidget* old_widget = plot_widget;
// 	plot_widget = new QWidget();
// 	plot_widget->setLayout(layout); 
// 	//plot_widget->resize(old_widget->size());
// 

// 	this->layout()->replaceWidget(old_widget, plot_widget);
// 	delete old_widget;
// 	//this->layout()->invalidate(); 



}

void VolatilityHisGroup::onRescale() {
	for (VolatilityHisGroupPlot* plot : plots())
	{
		plot->onRescale();
	}
}

QVariant  VolatilityHisGroup::getLayoutData() {
	QVariantList  valist;   
	QGridLayout* layout = static_cast<QGridLayout*>(plot_widget->layout());
	int row_count = layout->rowCount();
	int col_count = layout->columnCount();
	valist << row_count << col_count;
	for (int i = 0; i < row_count; ++i)
	{
		for (int j = 0; j < col_count; ++j) {

			auto item = layout->itemAtPosition(i, j);
			if (item&&item->widget()) {
				if (QItemWidget* item_widget = qobject_cast<QItemWidget*>(item->widget()))
				{
					if (VolatilityHisGroupPlot* plot = item_widget->plot())
					{
						QStringList items;
						items <<QString::number(i)
							<< QString::number(j)
							<< ExchangeIdText[plot->getExchange()]
							<< plot->getUnderlying()
							<< plot->getExpiry()
							<< plot->getStrikeText()
							<< QString::number(plot->getStrike());
						valist << items.join(",");
					}
				}

			}

		}
	}  
	return valist;
}
void VolatilityHisGroup::onSaveLayout() { 
	QSettings setting(CONFIG_FILE_PATH, QSettings::IniFormat);   
	setting.setValue(QString("ColumnLayout/VolatilityHisGroup/Layout"), getLayoutData());
}

void VolatilityHisGroup::restoreLayout(const QVariant& layoutdata) { 
	QVariantList valist;
	if (!layoutdata.isValid())
	{
		QSettings setting(CONFIG_FILE_PATH, QSettings::IniFormat);
		QVariant layoutdata2 = setting.value(QString("ColumnLayout/VolatilityHisGroup/Layout"));
		if (!layoutdata2.isValid())
		{
			return;
		}
		valist = layoutdata2.toList();
	}
	else {
		valist = layoutdata.toList();
	}
	if (valist.size()<2)
	{
		// invalid
		return;
	}

	bool ok = false;
	int row_count = valist[0].toInt(&ok);
	if (!ok)
	{
		return;
	}
	int col_count = valist[1].toInt(&ok);
	if (!ok)
	{
		return;
	}
	if (row_count<row_spinbox->minimum() || row_count> row_spinbox->maximum())
	{
		return; 
	}
	if (col_count < column_spinbox->minimum() || col_count > column_spinbox->maximum())
	{
		return;
	}
	row_spinbox->setValue(row_count);
	column_spinbox->setValue(col_count);
	 
	QStringList  layoutlist;
	for (int i = 2; i < valist.size(); ++i)
	{
		layoutlist << valist[i].toString();
	}

	disconnect(row_spinbox, SIGNAL(valueChanged(int)), this, SLOT(valueChanged(int)));
	disconnect(column_spinbox, SIGNAL(valueChanged(int)), this, SLOT(valueChanged(int)));


	QWidget* old_widget = plot_widget;
	QGridLayout* glayout = new QGridLayout();
	for (int i = 0; i < row_count; ++i)
	{
		for (int j = 0; j < col_count; ++j)
		{
			glayout->addWidget(new QItemWidget(i, j), i, j);
		}
	}
	for (int i = 0; i < row_count; i++)
	{
		glayout->setRowStretch(i, 1);
	}
	for (int i = 0; i < col_count; i++)
	{
		glayout->setColumnStretch(i, 1);
	}
	for (const QString& ss:layoutlist) {
		QStringList items = ss.split(",");
		if (items.size() >= 7)
		{
			int row = items[0].toInt();
			int col = items[1].toInt();
			QString exchange_item = items[2];
			QString underlying = items[3];
			QString expriy = items[4];
			QString strike = items[5];
			double _strike = items[6].toDouble();

			auto item = glayout->itemAtPosition(row, col);
			if (item&&item->widget()) {
				if (QItemWidget* item_widget = qobject_cast<QItemWidget*>(item->widget()))
				{ 
					item_widget->setPlot(exchange_item, underlying, expriy, strike, _strike);
				}

			}
		}  
	} 
	plot_widget = new QWidget();
	plot_widget->setLayout(glayout);
	this->layout()->replaceWidget(old_widget, plot_widget);
	delete old_widget;
	 

	connect(row_spinbox, SIGNAL(valueChanged(int)), this, SLOT(valueChanged(int)));
	connect(column_spinbox, SIGNAL(valueChanged(int)), this, SLOT(valueChanged(int)));
// 	disconnect(model, SIGNAL(itemChanged(QStandardItem *)), this, SLOT(itemChanged(QStandardItem *)));
// 

// 	int count = model->rowCount();
// 	QMap<int, VolatilityHisGroupPlot*>  mapIndexToPlots;
// 	for (int i = 0; i < count; ++i)
// 	{
// 		QStandardItem*  exchange_item = model->item(i);
// 		for (int i = 0; i < exchange_item->rowCount(); ++i)
// 		{
// 			QStandardItem*  underlying_item = exchange_item->child(i);
// 			for (int i = 0; i < underlying_item->rowCount(); ++i)
// 			{
// 				QStandardItem*  expriy_item = underlying_item->child(i);
// 				for (int i = 0; i < expriy_item->rowCount(); ++i)
// 				{
// 					QStandardItem*  strike_item = expriy_item->child(i);
// 					QStringList items;
// 					items << exchange_item->text()
// 						<< underlying_item->text()
// 						<< expriy_item->text()
// 						<< strike_item->text();
// 
// 					QString text = items.join(","); 
// 					if (layoutlist.contains(text))
// 					{
// 						strike_item->setCheckState(Qt::Checked);
// 						auto exchange = ExchangeIdText.key(exchange_item->text());
// 						QString underlying = underlying_item->text();
// 						QString expriy = expriy_item->text();
// 						double _strike = strike_item->data().toDouble();
// 
// 						auto _modelPlot = new VolatilityHisGroupPlot(MarketDataHisType::VOLATILITY
// 							, exchange
// 							, underlying
// 							, expriy
// 							, _strike
// 							, strike_item->text());
// 						_modelPlot->setTheoreticalVolatilityVisible(_theoreticalVolatilityAciton->isChecked());
// 						_modelPlot->setMarketVolatilityVisible(_marketVolatilityAciton->isChecked());
// 						_modelPlot->setUseLastTradingDay(_lastTradingDayCheckBox->isChecked());						 
// 						connect(&InstrumentDataModel::getInstance()
// 							, &InstrumentDataModel::timerVolatilityUpdated
// 							, _modelPlot, &VolatilityHisGroupPlot::onUpdate);						 
// 						mapIndexToPlots[layoutlist.indexOf(text)] = _modelPlot;
// 					}
// 					else {
// 						strike_item->setCheckState(Qt::Unchecked);
// 					}
// 
// 				}
// 			}
// 		}
// 	}
// 
// 	plots.clear();
// 	for (int i = 0; i < valist.size(); ++i)
// 	{
// 		if (mapIndexToPlots.contains(i))
// 		{
// 			plots << mapIndexToPlots[i];
// 		} 
// 	}
// 	_rebuildPlotWidget();
// 	connect(model, SIGNAL(itemChanged(QStandardItem *)), this, SLOT(itemChanged(QStandardItem *)));
}

void VolatilityHisGroup::valueChanged(int) {
	_rebuildPlotWidget();  
}
void VolatilityHisGroup::displayStrikes() {  
	if (_displayStrikesDialog == Q_NULLPTR)
	{
		_displayStrikesDialog = new QDisplayStrikesDialog(this);
		_displayStrikesDialog->move(qMax(0, this->pos().x() - _displayStrikesDialog->width())
			, this->pos().y());
	}
	if (_displayStrikesDialog->isVisible())
	{
		_displayStrikesDialog->raise();
	}
	else {
		_displayStrikesDialog->show();
	}


// 	for (VolatilityHisGroupPlot* plot : plots)
// 	{
// 		disconnect(&InstrumentDataModel::getInstance()
// 			, &InstrumentDataModel::timerVolatilityUpdated
// 			, plot, &VolatilityHisGroupPlot::onUpdate);
// 	}
// 
// 	//disconnect(model, SIGNAL(itemChanged(QStandardItem *)), this, SLOT(itemChanged(QStandardItem *)));
// 	int count = model->rowCount();
// 	for (int i=0;i<count;++i)
// 	{
// 		QStandardItem*  exchange_item =  model->item(i); 
// 		for (int i=0;i< exchange_item->rowCount();++i)
// 		{
// 			QStandardItem*  underlying_item = exchange_item->child(i);
// 			for (int i = 0; i < underlying_item->rowCount(); ++i)
// 			{
// 				QStandardItem*  expriy_item = underlying_item->child(i);
// 				for (int i = 0; i < expriy_item->rowCount(); ++i)
// 				{
// 					QStandardItem*  strike_item = expriy_item->child(i);
// 					strike_item->setCheckState(Qt::Unchecked);
// 				}
// 			} 
// 		} 
// 	} 
// 	//connect(model, SIGNAL(itemChanged(QStandardItem *)), this, SLOT(itemChanged(QStandardItem *)));
// 
// 	QWidget* old_widget = plot_widget;
// 	plot_widget = new QWidget(); 
// 	this->layout()->replaceWidget(old_widget, plot_widget);
// 	delete old_widget; 
// 	plots.clear();
// 	this->layout()->invalidate();
}
#include "VolatilitySurfaceWidget.h"
#include "VolatilityParametersWidget.h"
#include "InstrumentDataModel.h"
#include "VolatilityManagerModel.h"
#include "WingModelPlot.h"
#include "LocalLinearModelPlot.h"
#include "CombinePlot.h"
#include "EnhancedWingCurveVCSCPlot.h"
#include "MarketImpliedCurve.h"
#include "RestrainedMarketImpliedCurvePlot.h"
#include "VolatilityRiskPlot.h"
#include "VolatityCombinePlotWidget.h"
#include <QGroupBox>
#include <QSettings>
#include <QMessageBox>

VolatilitySurfaceWidget::VolatilitySurfaceWidget(ExchangeId exchangeId_, QString underlyingId_, bool onlyContinuous_, QWidget *parent)
	: QWidget(parent), _exchangeId(exchangeId_), _underlyingId(underlyingId_), _onlyContinuous(onlyContinuous_)
{
	ui.setupUi(this);

	ui.horizontalLayout->setSpacing(0);
	ui.horizontalLayout->setContentsMargins(0, 0, 0, 0);
	ui.horizontalLayout->setStretch(0, 1);
	ui.horizontalLayout->setStretch(1, 1);

// 	ui.verticalLayout->setSpacing(0);
// 	ui.verticalLayout->setContentsMargins(0, 0, 0, 0);

	initialize();
}

void VolatilitySurfaceWidget::initialize()
{
	QSettings numOfLine(CONFIG_FILE_PATH, QSettings::IniFormat);
	auto graphNumInLine = numOfLine.value("GlobalSetting/VolGraphNumInLine").toInt();
	if (graphNumInLine)
	{
		_graphNumInLine = graphNumInLine;
	}
	else
	{
		_graphNumInLine = 3;
		numOfLine.setValue("GlobalSetting/VolGraphNumInLine", _graphNumInLine);
	}

	//  [6/8/2020 liujl5]
	//auto expiryDates = InstrumentDataModel::getInstance().getExpiryDateForUnderlying(_exchangeId, _underlyingId);
	QVector<QDate> expiryDates;
	if (_onlyContinuous) {
		// 只显示所有isResponding为true的期限
		expiryDates = InstrumentDataModel::getInstance().getContinuousExpiryDateForUnderlying(_exchangeId, _underlyingId);
	}
	else {
		expiryDates = InstrumentDataModel::getInstance().getExpiryDateForUnderlying(_exchangeId, _underlyingId);
	}
	 
 
	_expiry2IndexMap.clear();
	for (auto const &expiry : expiryDates)
	{
		addExpiry(expiry);
	}
	if (expiryDates.size())
	{
		_widgetsForExpiry[expiryDates[0]].second->focusIn();
	}
	 
	for (auto& _pair: _widgetsForExpiry)
	{
		VolatilityCurvePlot* plot = _pair.second; 
		connect(plot, SIGNAL(repoted()), this, SLOT(onRepoted())); 
	}
	onRepoted();

	connect(&VolatilityManagerModel::getInstance(), &VolatilityManagerModel::currentAppliedCurveChanged, this, &VolatilitySurfaceWidget::onCurrentCurveChanged);

	hideTab();
}

void VolatilitySurfaceWidget::hideTab()
{
	if (ui.tabWidget)
	{
		ui.tabWidget->hide();
		ui.horizontalLayout->setStretch(0, 0);
	}
	_hideTabStatus = true;
}

void VolatilitySurfaceWidget::showTab()
{
	if (ui.tabWidget)
	{
		ui.tabWidget->show();
		ui.horizontalLayout->setStretch(0, 1);
	}
	_hideTabStatus = false;
}
void VolatilitySurfaceWidget::onRepoted() {
	// 解决应用崩溃问题 [7/4/2020 liujl5]
	QList<QwtPlot*>  _plots;
	for (auto& _pair : _widgetsForExpiry)
	{
		VolatilityCurvePlot* plot = _pair.second;
		_plots << plot;
		if (plot->getVolatilityRiskPlot())
		{
			_plots << plot->getVolatilityRiskPlot();
		} 
	} 

	updateMargins(_plots);
}

void VolatilitySurfaceWidget::onCurrentCurveChanged(ExchangeId exchangeId_, QString const& underlyingId_, QDate const& expiryDate_, std::shared_ptr<VolatilityCurve> curve_)
{
	if (_exchangeId != exchangeId_ || _underlyingId != underlyingId_)
		return;
	if (_widgetsForExpiry.find(expiryDate_) == _widgetsForExpiry.end())
		return;
	auto &pair = _widgetsForExpiry[expiryDate_];
	pair.first->setCurrentCurve(curve_);

	// 应用曲线崩溃问题 [7/4/2020 liujl5]
	if (VolatilityCurvePlot* plot = pair.second)
	{
		disconnect(plot, SIGNAL(repoted()), this, SLOT(onRepoted()));
	}

	VolatilityCurvePlot* volatilityCurvePlot = nullptr;
	switch (curve_->curveTypeId)
	{
	case CurveTypeId::Wing:
	case CurveTypeId::VcFittedWing:
	case CurveTypeId::EnhancedWingCurveVC:
		volatilityCurvePlot = new WingModelPlot(_exchangeId, _underlyingId, curve_->expiryDate, std::dynamic_pointer_cast<WingModelCurve>(curve_));
		break;
	case CurveTypeId::EnhancedWingCurveVCSC:
		volatilityCurvePlot = new EnhancedWingCurveVCSCPLot(_exchangeId, _underlyingId, curve_->expiryDate, std::dynamic_pointer_cast<EnhancedWingCurveVCSC>(curve_));
		break;
	case CurveTypeId::RestrainedMarketImplied:
		volatilityCurvePlot = new RestrainedMarketImpliedCurvePlot(_exchangeId, _underlyingId, curve_->expiryDate, std::dynamic_pointer_cast<RestrainedMarketImpliedCurve>(curve_));
		break;
	case CurveTypeId::LocalLinear:
		volatilityCurvePlot = new LocalLinearModelPlot(_exchangeId, _underlyingId, curve_->expiryDate, std::dynamic_pointer_cast<LocalLinearModelCurve>(curve_));
		break;
	case CurveTypeId::CombineMA:
		volatilityCurvePlot = new CombinePlot(_exchangeId, _underlyingId, curve_->expiryDate, std::dynamic_pointer_cast<CombineCurve>(curve_));
		break;
	case CurveTypeId::MarketImplied:
		volatilityCurvePlot = new VolatilityCurvePlot(_exchangeId, _underlyingId, curve_->expiryDate, curve_);
		break;
	case CurveTypeId::WeightedAverage:
		volatilityCurvePlot = new VolatilityCurvePlot(_exchangeId, _underlyingId, curve_->expiryDate, curve_);
		break;
	default:
		volatilityCurvePlot = new VolatilityCurvePlot(_exchangeId, _underlyingId, curve_->expiryDate, curve_);
		break;
	}
	
	//  修改波动率曲线[2/28/2020 ljl]
	//auto replacedWidget = ui.gridLayout->replaceWidget(pair.second, volatilityCurvePlot);	
	VolatilityRiskPlot* riskPlot = new VolatilityRiskPlot(_exchangeId, _underlyingId, curve_->expiryDate);
	volatilityCurvePlot->setVolatilityRiskPlot(riskPlot);
	riskPlot->setFixedHeight(120);
	QWidget* widget = new VolatityCombinePlotWidget(volatilityCurvePlot, riskPlot);	
	auto replacedWidget = ui.gridLayout->replaceWidget(pair.second->parentWidget(), widget);

	// 先修改了 pair值，一切妥当之后再删除旧widget[7/4/2020 liujl5]
// 	replacedWidget->widget()->deleteLater();
// 	delete replacedWidget;
	pair.second = volatilityCurvePlot;
	volatilityCurvePlot->initialize();
	auto parametersWidget = pair.first;
	connect(parametersWidget, &VolatilityParametersWidget::edited, volatilityCurvePlot, &VolatilityCurvePlot::edit);
	connect(parametersWidget, &VolatilityParametersWidget::saved, volatilityCurvePlot, &VolatilityCurvePlot::save);
	connect(parametersWidget, &VolatilityParametersWidget::reverted, volatilityCurvePlot, &VolatilityCurvePlot::revert);
	connect(volatilityCurvePlot, &VolatilityCurvePlot::canvasClicked, this, &VolatilitySurfaceWidget::onCanvasClicked);
	connect(volatilityCurvePlot, &VolatilityCurvePlot::doubleClicked, this, &VolatilitySurfaceWidget::onCanvasDoubleClicked);
	connect(volatilityCurvePlot, SIGNAL(repoted()), this, SLOT(onRepoted()));
	connect(this, &VolatilitySurfaceWidget::showBackupCurveToggled, volatilityCurvePlot, &VolatilityCurvePlot::onShowBackupCurveToggled);

	// 先修改了 pair值，一切妥当之后再删除旧widget[7/4/2020 liujl5]
	replacedWidget->widget()->deleteLater();
	delete replacedWidget;
}

void VolatilitySurfaceWidget::addExpiry(QDate const& expiry_)
{
	int index = 0;
	for (auto key : _widgetsForExpiry.keys())
	{
		if (key > expiry_)
			break;
		++index;
	}
	auto parametersWidget = new VolatilityParametersWidget(_exchangeId, _underlyingId, expiry_, ui.tabWidget);
	VolatilityCurvePlot* volatilityCurvePlot = nullptr;
	auto currentCurve = VolatilityManagerModel::getInstance().getCurrentCurve(_exchangeId, _underlyingId, expiry_);
	if (!currentCurve)
	{
		volatilityCurvePlot = new VolatilityCurvePlot(_exchangeId, _underlyingId, expiry_);
	}
	else
	{
		parametersWidget->setCurrentCurve(currentCurve);
		switch (currentCurve->curveTypeId)
		{
		case CurveTypeId::Wing:
		case CurveTypeId::VcFittedWing:
		case CurveTypeId::EnhancedWingCurveVC:
			volatilityCurvePlot = new WingModelPlot(_exchangeId, _underlyingId, expiry_, std::dynamic_pointer_cast<WingModelCurve>(currentCurve));
			break;
		case CurveTypeId::EnhancedWingCurveVCSC:
			volatilityCurvePlot = new EnhancedWingCurveVCSCPLot(_exchangeId, _underlyingId, expiry_, std::dynamic_pointer_cast<EnhancedWingCurveVCSC>(currentCurve));
			break;
		case CurveTypeId::RestrainedMarketImplied:
			volatilityCurvePlot = new RestrainedMarketImpliedCurvePlot(_exchangeId, _underlyingId, expiry_, std::dynamic_pointer_cast<RestrainedMarketImpliedCurve>(currentCurve));
			break;
		case CurveTypeId::LocalLinear:
			volatilityCurvePlot = new LocalLinearModelPlot(_exchangeId, _underlyingId, expiry_, std::dynamic_pointer_cast<LocalLinearModelCurve>(currentCurve));
			break;
		case CurveTypeId::CombineMA:
			volatilityCurvePlot = new CombinePlot(_exchangeId, _underlyingId, expiry_, std::dynamic_pointer_cast<CombineCurve>(currentCurve));
			break;
		case CurveTypeId::MarketImplied:
			volatilityCurvePlot = new VolatilityCurvePlot(_exchangeId, _underlyingId, expiry_, currentCurve);
			break;
		case CurveTypeId::WeightedAverage:
			volatilityCurvePlot = new VolatilityCurvePlot(_exchangeId, _underlyingId, expiry_, currentCurve);
			break;
		default:
			volatilityCurvePlot = new VolatilityCurvePlot(_exchangeId, _underlyingId, expiry_, currentCurve);
			break;
		}
	}
	volatilityCurvePlot->initialize();
	auto tab = ui.tabWidget->insertTab(index, parametersWidget, _underlyingId + " " + expiry_.toString("yyyy-MM-dd"));
	_expiry2IndexMap[expiry_] = index;
	for (int i = ui.gridLayout->count(); i > index; --i)
	{
		auto widget = ui.gridLayout->takeAt(i - 1);
		ui.gridLayout->addItem(widget, i / _graphNumInLine, i % _graphNumInLine, 1, 1);
	}

	//  修改波动率曲线[2/28/2020 ljl]
	//ui.gridLayout->addWidget(volatilityCurvePlot, index / _graphNumInLine, index % _graphNumInLine, 1, 1);
	{    
		VolatilityRiskPlot* riskPlot = new VolatilityRiskPlot(_exchangeId, _underlyingId, expiry_);
		volatilityCurvePlot->setVolatilityRiskPlot(riskPlot);
		riskPlot->setFixedHeight(120);  

		QWidget* widget = new VolatityCombinePlotWidget (volatilityCurvePlot, riskPlot);
		ui.gridLayout->addWidget(widget, index / _graphNumInLine, index % _graphNumInLine, 1, 1);

		widget->setMinimumSize(200, 200);
	}
	 

	for (int row = 0; row < (ui.gridLayout->count()-1) / _graphNumInLine + 1; row++)
	{
		ui.gridLayout->setRowStretch(row, 1);
	}

	// 解决不充满问题 _graphNumInLine->qMin(_widgetsForExpiry.size()+1, _graphNumInLine)  [7/2/2020 liujl5] 
	for (int col = 0; col < qMin(_widgetsForExpiry.size()+1, _graphNumInLine) ; col++)
	{
		ui.gridLayout->setColumnStretch(col, 1);
	}
	_widgetsForExpiry[expiry_] = qMakePair(parametersWidget, volatilityCurvePlot);
	 
	connect(parametersWidget, &VolatilityParametersWidget::edited, &VolatilityManagerModel::getInstance(), &VolatilityManagerModel::onEdit);
	connect(parametersWidget, &VolatilityParametersWidget::saved, &VolatilityManagerModel::getInstance(), &VolatilityManagerModel::onSave);
	connect(parametersWidget, &VolatilityParametersWidget::reverted, &VolatilityManagerModel::getInstance(), &VolatilityManagerModel::onRevert);
	connect(parametersWidget, &VolatilityParametersWidget::refited, &VolatilityManagerModel::getInstance(), &VolatilityManagerModel::onRequestRefit);
	connect(parametersWidget, &VolatilityParametersWidget::edited, volatilityCurvePlot, &VolatilityCurvePlot::edit);
	connect(parametersWidget, &VolatilityParametersWidget::saved, volatilityCurvePlot, &VolatilityCurvePlot::save);
	connect(parametersWidget, &VolatilityParametersWidget::reverted, volatilityCurvePlot, &VolatilityCurvePlot::revert);
	connect(volatilityCurvePlot, &VolatilityCurvePlot::canvasClicked, this, &VolatilitySurfaceWidget::onCanvasClicked);
	connect(volatilityCurvePlot, &VolatilityCurvePlot::doubleClicked, this, &VolatilitySurfaceWidget::onCanvasDoubleClicked);
	connect(this, &VolatilitySurfaceWidget::showBackupCurveToggled, volatilityCurvePlot, &VolatilityCurvePlot::onShowBackupCurveToggled);
}

void VolatilitySurfaceWidget::onNewInstrument(std::shared_ptr<InstrumentData> pInstrument_)
{
	if (pInstrument_->exchangeId != _exchangeId || pInstrument_->underlyingId != _underlyingId) return;
	if (_widgetsForExpiry.contains(pInstrument_->expiryDate)) return;
	addExpiry(pInstrument_->expiryDate);
}

void VolatilitySurfaceWidget::onCanvasClicked(QDate expiryDate_)
{
	if (!_expiry2IndexMap.contains(expiryDate_))
		return;

	if (ui.tabWidget->currentIndex() != _expiry2IndexMap[expiryDate_])
	{
		_widgetsForExpiry[_expiry2IndexMap.key(ui.tabWidget->currentIndex())].second->focusOut();
		ui.tabWidget->setCurrentIndex(_expiry2IndexMap[expiryDate_]);
		_widgetsForExpiry[expiryDate_].second->focusIn();
	}
}

void VolatilitySurfaceWidget::onCanvasDoubleClicked(QDate expiryDate_)
{
	if (!_expiry2IndexMap.contains(expiryDate_))
		return;

	onCanvasClicked(expiryDate_);
	if (!_zoomInStatus)
	{
		for (auto& date : _widgetsForExpiry.keys())
		{
			if (auto pCurve = _widgetsForExpiry[date].second; pCurve /*&& date != expiryDate_*/)
			{
				//  [2/28/2020 liujl5]
				//pCurve->hide();
				if (date == expiryDate_)
				{
					// add  pCurve->parentWidget()->show();[3/18/2020 liujl5]
					if (!pCurve->parentWidget()->isVisible())
					{
						pCurve->parentWidget()->show();
					}
					pCurve->setVolatilityRiskVisible(true);
				}
				else
				{
					pCurve->parentWidget()->hide();
				}

			}
		}
		auto index = _expiry2IndexMap[expiryDate_];
		auto zoomInRow = index / _graphNumInLine;
		auto zoomInCol = index % _graphNumInLine;
		for (int row = 0; row < (ui.gridLayout->count() - 1) / _graphNumInLine + 1; row++)
		{
			if (row == zoomInRow)
			{
				ui.gridLayout->setRowStretch(row, 1);
			}
			else
			{
				ui.gridLayout->setRowStretch(row, 0);
			}
		}
		for (int col = 0; col < _graphNumInLine; col++)
		{
			if (col == zoomInCol)
			{
				ui.gridLayout->setColumnStretch(col, 1);
			}
			else
			{
				ui.gridLayout->setColumnStretch(col, 0);
			}
		}
		_zoomInStatus = true;
	}
	else
	{
		for (auto& date : _widgetsForExpiry.keys())
		{
			if (auto pCurve = _widgetsForExpiry[date].second; pCurve)
			{
				//  [2/28/2020 liujl5]
				//pCurve->show(); 
				if (date == expiryDate_)
				{
					pCurve->setVolatilityRiskVisible(false);
				}
				else {
					pCurve->parentWidget()->show();
				}
			}
		}
		for (int row = 0; row < (ui.gridLayout->count() - 1) / _graphNumInLine + 1; row++)
		{
			ui.gridLayout->setRowStretch(row, 1);
		}
		for (int col = 0; col < _graphNumInLine; col++)
		{
			ui.gridLayout->setColumnStretch(col, 1);
		}
		_zoomInStatus = false;
	}
}

void VolatilitySurfaceWidget::onGlobalEditClicked()
{
	auto currentIndex = ui.tabWidget->currentIndex();
	auto date = _expiry2IndexMap.key(currentIndex);
	if (date != QDate())
	{
		auto parametersWidget = _widgetsForExpiry[date].first;
		parametersWidget->onEditClick();
	}
}

void VolatilitySurfaceWidget::onGlobalSaveClicked()
{
	auto currentIndex = ui.tabWidget->currentIndex();
	auto date = _expiry2IndexMap.key(currentIndex);
	if (date != QDate())
	{
		auto parametersWidget = _widgetsForExpiry[date].first;
		parametersWidget->onSaveClick();
	}
}

void VolatilitySurfaceWidget::onGlobalDiscardClicked()
{
	auto currentIndex = ui.tabWidget->currentIndex();
	auto date = _expiry2IndexMap.key(currentIndex);
	if (date != QDate())
	{
		auto parametersWidget = _widgetsForExpiry[date].first;
		parametersWidget->onRevertClick();
	}
}

void VolatilitySurfaceWidget::onRescaleAllClicked()
{
	for (auto& pair : _widgetsForExpiry)
	{
		auto curve = pair.second;
		curve->rescale();
	}
}

bool VolatilitySurfaceWidget::autoForceRefit(QDate expiryDate_)
{
	if (!_expiry2IndexMap.contains(expiryDate_))
		return false;

	auto curvePlot = _widgetsForExpiry[expiryDate_].second;
	if (!VolatilityManagerModel::getInstance().isEditing(curvePlot->getCurveName()))
	{
		if (!_zoomInStatus)
		{
			onCanvasDoubleClicked(expiryDate_);
		}
		else
		{
			onCanvasDoubleClicked(expiryDate_);
			onCanvasDoubleClicked(expiryDate_);
		}
		onGlobalEditClicked();
		curvePlot->refit();

		// auto rescale [7/2/2020 liujl5]
		curvePlot->rescale();

		return true;
	}
	else
	{
		QMessageBox::warning(0, "vol曲线编辑模式冲突", "有多于一个窗口在编辑同一条vol曲线, \n请只保留一个处于编辑状态, \ncurvename=" + curvePlot->getCurveName());
		return false;
	}
}

QList<QString> VolatilitySurfaceWidget::getEditingCurveNames()
{
	QList<QString> ret;
	for (auto& pair : _widgetsForExpiry)
	{
		auto curve = pair.second;
		if (curve->isEdit())
		{
			ret << curve->getCurveName();
		}
	}
	return ret;
}

bool VolatilitySurfaceWidget::getOnlyContinuous()
{
	return _onlyContinuous;
}

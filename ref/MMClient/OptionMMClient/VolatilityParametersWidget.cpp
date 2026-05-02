#include "VolatilityParametersWidget.h"
#include "AddCurveDialog.h"
#include "SetCurveDialog.h"
#include "LocalLinearCurveMatrixDelegate.h"
#include "RestrainedMarketImpliedCurve.h"

#include <QTableWidget>
#include <QtGlobal>
#include <QMessageBox>

VolatilityParametersWidget::VolatilityParametersWidget(ExchangeId exchangeId_, QString underlyingId_, QDate expiryDate_, QWidget *parent)
	: QWidget(parent), _exchangeId(exchangeId_), _underlyingId(underlyingId_), _expiryDate(expiryDate_)
{
	ui.setupUi(this);
	connect(ui.addCurvePushButton, &QPushButton::clicked, 
		[this]()
	{
		std::shared_ptr<AddCurveDialog> dialog = std::make_shared<AddCurveDialog>(ExchangeIdText[_exchangeId], _underlyingId, _expiryDate.toString("yyyy-MM-dd"));
		dialog->exec();
	});
	connect(ui.setCurvePushButton, &QPushButton::clicked,
		[this]()
	{
		std::shared_ptr<SetCurveDialog> dialog = std::make_shared<SetCurveDialog>(_exchangeId, _underlyingId, _expiryDate);
		dialog->exec();
	});
	connect(ui.editPushButton, &QPushButton::clicked, this, &VolatilityParametersWidget::onEditClick);
	connect(ui.savePushButton, &QPushButton::clicked, this, &VolatilityParametersWidget::onSaveClick);
	connect(ui.revertPushButton, &QPushButton::clicked, this, &VolatilityParametersWidget::onRevertClick);
	connect(ui.refitPushButton, &QPushButton::clicked, this, &VolatilityParametersWidget::onRefitClick);
	connect(ui.autoFitCurveCheckBox, &QCheckBox::toggled, ui.refitPushButton, &QPushButton::setDisabled);

	ui.savePushButton->setEnabled(false);
	ui.revertPushButton->setEnabled(false);
	ui.editPushButton->setEnabled(false);
	ui.refitPushButton->setEnabled(false);
}

void VolatilityParametersWidget::setCurrentCurve(std::shared_ptr<VolatilityCurve> curve_)
{
	for (auto connection : _connections)
		disconnect(connection);
	_connections.clear();
	_itemsMap.clear();

	ui.currentCurveLineEdit->setText(curve_->curveName);
	ui.curveTypeLineEdit->setText(CurveTypeIdText[curve_->curveTypeId]);
	ui.autoFitCurveCheckBox->setChecked(curve_->isAutoFitCurve);
	ui.autoFitOffsetCheckBox->setChecked(curve_->isAutoFitOffset);
	ui.referenceFixedCheckBox->setChecked(curve_->isFutureReferenceFixed);
	ui.minFitStrikeDoubleSpinBox->setValue(curve_->minSpot);
	ui.maxFitStrikeDoubleSpinBox->setValue(curve_->maxSpot);
	ui.minFitSigmaDoubleSpinBox->setValue(curve_->minSigma);
	ui.maxFitSigmaDoubleSpinBox->setValue(curve_->maxSigma);
	ui.futureReferenceDoubleSpinBox->setValue(curve_->futureReference);

	ui.currentCurveLineEdit->setEnabled(false);
	ui.curveTypeLineEdit->setEnabled(false);
	ui.autoFitCurveCheckBox->setEnabled(false);
	ui.autoFitOffsetCheckBox->setEnabled(false);
	ui.referenceFixedCheckBox->setEnabled(false);
	ui.minFitStrikeDoubleSpinBox->setEnabled(false);
	ui.maxFitStrikeDoubleSpinBox->setEnabled(false);
	ui.minFitSigmaDoubleSpinBox->setEnabled(false);
	ui.maxFitSigmaDoubleSpinBox->setEnabled(false);
	ui.futureReferenceDoubleSpinBox->setEnabled(false);
	ui.editPushButton->setEnabled(true);
	ui.refitPushButton->setDisabled(ui.autoFitCurveCheckBox->isChecked());

	ui.tableView->setEnabled(false);
	ui.tableView->verticalHeader()->show();
	ui.tableView->horizontalHeader()->show();
	ui.tableView->setModel(curve_.get());
	if (curve_->curveTypeId == CurveTypeId::LocalLinear)
	{
		auto itemDelegate = new LocalLinearCurveMatrixDelegate(this);
		ui.tableView->setItemDelegate(itemDelegate);
	}else if (curve_->curveTypeId == CurveTypeId::RestrainedMarketImplied)
	{
		auto itemDelegate = new RestrainedMarketImpliedCurveDelegate(this);
		ui.tableView->setItemDelegate(itemDelegate); 
	}

	_connections.push_back(connect(curve_.get(), &VolatilityCurve::autoFitCurveChanged, ui.autoFitCurveCheckBox, &QCheckBox::setChecked));
	_connections.push_back(connect(curve_.get(), &VolatilityCurve::autoFitOffsetChanged, ui.autoFitOffsetCheckBox, &QCheckBox::setChecked));
	_connections.push_back(connect(curve_.get(), &VolatilityCurve::futureReferenceFixedChanged, ui.referenceFixedCheckBox, &QCheckBox::setChecked));
	_connections.push_back(connect(curve_.get(), &VolatilityCurve::minSpotChanged, ui.minFitStrikeDoubleSpinBox, &QDoubleSpinBox::setValue));
	_connections.push_back(connect(curve_.get(), &VolatilityCurve::maxSpotChanged, ui.maxFitStrikeDoubleSpinBox, &QDoubleSpinBox::setValue));
	_connections.push_back(connect(curve_.get(), &VolatilityCurve::minSigmaChanged, ui.minFitSigmaDoubleSpinBox, &QDoubleSpinBox::setValue));
	_connections.push_back(connect(curve_.get(), &VolatilityCurve::maxSigmaChanged, ui.maxFitSigmaDoubleSpinBox, &QDoubleSpinBox::setValue));
	_connections.push_back(connect(curve_.get(), &VolatilityCurve::futureReferenceChanged, ui.futureReferenceDoubleSpinBox, &QDoubleSpinBox::setValue));
	_connections.push_back(connect(curve_.get(), &VolatilityCurve::refitRequestedChanged, this, &VolatilityParametersWidget::onRifitRequestedChange));

	_connections.push_back(connect(ui.autoFitCurveCheckBox, &QCheckBox::clicked, curve_.get(), &VolatilityCurve::onAutoFitCurveChange)); 
	_connections.push_back(connect(ui.autoFitOffsetCheckBox, &QCheckBox::clicked, curve_.get(), &VolatilityCurve::onAutoFitOffsetChange));
	_connections.push_back(connect(ui.referenceFixedCheckBox, &QCheckBox::clicked, curve_.get(), &VolatilityCurve::onFutureReferenceFixedChange));
	_connections.push_back(connect(ui.minFitStrikeDoubleSpinBox, QOverload<double>::of(&QDoubleSpinBox::valueChanged), curve_.get(), &VolatilityCurve::onMinSpotChange));
	_connections.push_back(connect(ui.maxFitStrikeDoubleSpinBox, QOverload<double>::of(&QDoubleSpinBox::valueChanged), curve_.get(), &VolatilityCurve::onMaxSpotChange));
	_connections.push_back(connect(ui.minFitSigmaDoubleSpinBox, QOverload<double>::of(&QDoubleSpinBox::valueChanged), curve_.get(), &VolatilityCurve::onMinSigmaChange));
	_connections.push_back(connect(ui.maxFitSigmaDoubleSpinBox, QOverload<double>::of(&QDoubleSpinBox::valueChanged), curve_.get(), &VolatilityCurve::onMaxSigmaChange));
	_connections.push_back(connect(ui.futureReferenceDoubleSpinBox, QOverload<double>::of(&QDoubleSpinBox::valueChanged), curve_.get(), &VolatilityCurve::onFutureReferenceChange));
}

void VolatilityParametersWidget::onParameterChange(QString key, double value)
{
	_itemsMap[key]->setData(Qt::DisplayRole, value);
}

void VolatilityParametersWidget::onEditClick()
{
	if (ui.editPushButton->isEnabled() == false) return;

	if (VolatilityManagerModel::getInstance().isEditing(ui.currentCurveLineEdit->text()))
	{
		QMessageBox::warning(0, "vol曲线编辑模式冲突", "有多于一个窗口在编辑同一条vol曲线, \n请只保留一个处于编辑状态, \ncurvename=" + ui.currentCurveLineEdit->text());
		return;
	}

	_oldAutoFitCurve = ui.autoFitCurveCheckBox->isChecked();
	_oldAutoFitOffset = ui.autoFitOffsetCheckBox->isChecked();
	_oldReferenceFixed = ui.referenceFixedCheckBox->isChecked();
	_oldMinFitStrike = ui.minFitStrikeDoubleSpinBox->value();
	_oldMaxFitStrike = ui.maxFitStrikeDoubleSpinBox->value();
	_oldMinFitSigma = ui.minFitSigmaDoubleSpinBox->value();
	_oldMaxFitSigma = ui.maxFitSigmaDoubleSpinBox->value();
	_oldFutureReference = ui.futureReferenceDoubleSpinBox->value();

	ui.currentCurveLineEdit->setEnabled(false);
	ui.curveTypeLineEdit->setEnabled(false);
	ui.autoFitCurveCheckBox->setEnabled(true);
	ui.autoFitOffsetCheckBox->setEnabled(true);
	ui.referenceFixedCheckBox->setEnabled(true);
	ui.minFitStrikeDoubleSpinBox->setEnabled(true);
	ui.maxFitStrikeDoubleSpinBox->setEnabled(true);
	ui.minFitSigmaDoubleSpinBox->setEnabled(true);
	ui.maxFitSigmaDoubleSpinBox->setEnabled(true);
	ui.futureReferenceDoubleSpinBox->setEnabled(true);
	ui.tableView->setEnabled(true);
	ui.savePushButton->setEnabled(true);
	ui.revertPushButton->setEnabled(true);
	ui.editPushButton->setEnabled(false);
	ui.setCurvePushButton->setEnabled(false);
	emit edited(ui.currentCurveLineEdit->text());
}

void VolatilityParametersWidget::onSaveClick()
{
	if (ui.savePushButton->isEnabled() == false) return;
	ui.currentCurveLineEdit->setEnabled(false);
	ui.curveTypeLineEdit->setEnabled(false);
	ui.autoFitCurveCheckBox->setEnabled(false);
	ui.autoFitOffsetCheckBox->setEnabled(false);
	ui.referenceFixedCheckBox->setEnabled(false);
	ui.minFitStrikeDoubleSpinBox->setEnabled(false);
	ui.maxFitStrikeDoubleSpinBox->setEnabled(false);
	ui.minFitSigmaDoubleSpinBox->setEnabled(false);
	ui.maxFitSigmaDoubleSpinBox->setEnabled(false);
	ui.futureReferenceDoubleSpinBox->setEnabled(false);
	ui.tableView->setEnabled(false);
	ui.savePushButton->setEnabled(false);
	ui.revertPushButton->setEnabled(false);
	ui.editPushButton->setEnabled(true);
	ui.setCurvePushButton->setEnabled(true);
	ui.tableView->selectionModel()->clearSelection();
	emit saved(ui.currentCurveLineEdit->text());
}

void VolatilityParametersWidget::onRevertClick()
{
	if (ui.revertPushButton->isEnabled() == false) return;
	ui.autoFitCurveCheckBox->setChecked(_oldAutoFitCurve);
	ui.autoFitOffsetCheckBox->setChecked(_oldAutoFitOffset);
	ui.referenceFixedCheckBox->setChecked(_oldReferenceFixed);
	ui.minFitStrikeDoubleSpinBox->setValue(_oldMinFitStrike);
	ui.maxFitStrikeDoubleSpinBox->setValue(_oldMaxFitStrike);
	ui.minFitSigmaDoubleSpinBox->setValue(_oldMinFitSigma);
	ui.maxFitSigmaDoubleSpinBox->setValue(_oldMaxFitSigma);
	ui.futureReferenceDoubleSpinBox->setValue(_oldFutureReference);

	ui.currentCurveLineEdit->setEnabled(false);
	ui.curveTypeLineEdit->setEnabled(false);
	ui.autoFitCurveCheckBox->setEnabled(false);
	ui.autoFitOffsetCheckBox->setEnabled(false);
	ui.referenceFixedCheckBox->setEnabled(false);
	ui.minFitStrikeDoubleSpinBox->setEnabled(false);
	ui.maxFitStrikeDoubleSpinBox->setEnabled(false);
	ui.minFitSigmaDoubleSpinBox->setEnabled(false);
	ui.maxFitSigmaDoubleSpinBox->setEnabled(false);
	ui.futureReferenceDoubleSpinBox->setEnabled(false);
	ui.tableView->setEnabled(false);
	ui.savePushButton->setEnabled(false);
	ui.revertPushButton->setEnabled(false);
	ui.editPushButton->setEnabled(true);
	ui.setCurvePushButton->setEnabled(true);
	ui.tableView->selectionModel()->clearSelection();
	emit reverted(ui.currentCurveLineEdit->text());
}

void VolatilityParametersWidget::onRefitClick()
{
	ui.refitPushButton->setEnabled(false);
	emit refited(ui.currentCurveLineEdit->text());
}

void VolatilityParametersWidget::onRifitRequestedChange(bool refitRequested_)
{
	ui.refitPushButton->setDisabled(refitRequested_ || ui.autoFitCurveCheckBox->isChecked());
}
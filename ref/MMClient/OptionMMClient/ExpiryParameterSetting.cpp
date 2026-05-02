#include "ExpiryParameterSetting.h"
#include "InstrumentDataModel.h"

#include <QStyledItemDelegate>
#include <QHeaderView>

void LineDisplayEditor::mouseDoubleClickEvent(QMouseEvent *event)
{
	if (!_editMode)
	{
		setReadOnly(false);
		_editMode = true;
		QBrush myBrush(Qt::red, Qt::DiagCrossPattern);
		QPalette palette;
		palette.setBrush(QPalette::Text, myBrush);
		setPalette(palette);
		selectAll();
	}
	return QLineEdit::mouseDoubleClickEvent(event);
}

void LineDisplayEditor::focusOutEvent(QFocusEvent *event)
{
	if (_editMode)
	{
		setReadOnly(true);
		_editMode = false;
		QBrush myBrush(Qt::black, Qt::DiagCrossPattern);
		QPalette palette;
		palette.setBrush(QPalette::Text, myBrush);
		setPalette(palette);
		emit recoverValue();
	}
	return QLineEdit::focusOutEvent(event);
}

void LineDisplayEditor::keyPressEvent(QKeyEvent *event)
{
	switch (event->key())
	{
	case Qt::Key_Enter:
	case Qt::Key_Return:
		if (_editMode)
		{
			setReadOnly(true);
			_editMode = false;
			QBrush myBrush(Qt::black, Qt::DiagCrossPattern);
			QPalette palette;
			palette.setBrush(QPalette::Text, myBrush);
			setPalette(palette);
			emit setValue(text());
		}
		break;
	default:
		break;
	}
	return QLineEdit::keyPressEvent(event);
}

void ExpiryParameterSetting::UnderlyingController::resetPanicModeMultiplier(bool flag)
{
	for (auto expMap : ExpiryParameterSetting::getInstance().getExpiryMap()[exchangeId][underlyingId])
	{
		if (expMap->pExpiry->panicModeMultiplier != DOUBLE_MULTIPLIER)
		{
			ExpiryData newExpiryData = *expMap->pExpiry;
			newExpiryData.panicModeMultiplier = DOUBLE_MULTIPLIER;
			InstrumentDataModel::getInstance().updateExpiry(newExpiryData);
		}
	}
}

void ExpiryParameterSetting::UnderlyingController::recoverBaseOffsetStep()
{
	baseOffsetStep->setText(QString::number(baseOffsetStepNum, 'f', 2));
}

void ExpiryParameterSetting::UnderlyingController::recoverVolOffsetStep()
{
	volOffsetStep->setText(QString::number(volOffsetStepNum, 'f', 2));
}

void ExpiryParameterSetting::UnderlyingController::recoverSpreadManualMultiplierStep()
{
	spreadManualMultiplierStep->setText(QString::number(spreadManualMultiplierStepNum, 'f', 2));
}

void ExpiryParameterSetting::UnderlyingController::setBaseOffsetStep(QString newValue_)
{
	bool okFlag;
	auto doubleValue = newValue_.toDouble(&okFlag);
	if (okFlag)
	{
		baseOffsetStepNum = doubleValue;
	}
}

void ExpiryParameterSetting::UnderlyingController::setVolOffsetStep(QString newValue_)
{
	bool okFlag;
	auto doubleValue = newValue_.toDouble(&okFlag);
	if (okFlag)
	{
		volOffsetStepNum = doubleValue;
	}
}

void ExpiryParameterSetting::UnderlyingController::setSpreadManualMultiplierStep(QString newValue_)
{
	bool okFlag;
	auto doubleValue = newValue_.toDouble(&okFlag);
	if (okFlag)
	{
		spreadManualMultiplierStepNum = doubleValue;
	}
}

void ExpiryParameterSetting::UnderlyingController::plusSpreadManualMultiplier(bool flag)
{
	for (auto expMap : ExpiryParameterSetting::getInstance().getExpiryMap()[exchangeId][underlyingId])
	{
		ExpiryData newExpiryData = *expMap->pExpiry;
		newExpiryData.spreadManualMultiplier += round(spreadManualMultiplierStepNum * DOUBLE_MULTIPLIER);
		InstrumentDataModel::getInstance().updateExpiry(newExpiryData);
	}
}

void ExpiryParameterSetting::UnderlyingController::minusSpreadManualMultiplier(bool flag)
{
	for (auto expMap : ExpiryParameterSetting::getInstance().getExpiryMap()[exchangeId][underlyingId])
	{
		ExpiryData newExpiryData = *expMap->pExpiry;
		newExpiryData.spreadManualMultiplier -= round(spreadManualMultiplierStepNum * DOUBLE_MULTIPLIER);
		if (newExpiryData.spreadManualMultiplier < 0)
		{
			newExpiryData.spreadManualMultiplier = 0;
		}
		InstrumentDataModel::getInstance().updateExpiry(newExpiryData);
	}
}

void ExpiryParameterSetting::ExpiryController::recoverBaseOffset()
{
	baseOffsetEdit->setText(QString::number((double)pExpiry->baseOffset / pExpiry->minTickMultiplier, 'f', 2));
}

void ExpiryParameterSetting::ExpiryController::recoverVolOffset()
{
	volOffsetEdit->setText(QString::number((double)pExpiry->volOffset * 100 / DOUBLE_MULTIPLIER, 'f', 2));
}

void ExpiryParameterSetting::ExpiryController::recoverSpreadManualMultiplier()
{
	int digitNum = 1;
	auto spreadManualMultiplier = pExpiry->spreadManualMultiplier;
	if (spreadManualMultiplier % 10) digitNum = 4;
	else if (spreadManualMultiplier % 100) digitNum = 3;
	else if (spreadManualMultiplier % 1000) digitNum = 2;
	spreadManualMultiplierEdit->setText(QString::number((double)spreadManualMultiplier / DOUBLE_MULTIPLIER, 'f', digitNum));
	if (spreadManualMultiplier > DOUBLE_MULTIPLIER)
	{
		spreadManualMultiplierEdit->setStyleSheet("background-color:rgba(255,0,0,0.5)");
	}
	else if (spreadManualMultiplier < DOUBLE_MULTIPLIER)
	{
		spreadManualMultiplierEdit->setStyleSheet("background-color:rgba(0,255,0,0.5)");
	}
	else
	{
		spreadManualMultiplierEdit->setStyleSheet("background-color:white");
	}
}

void ExpiryParameterSetting::ExpiryController::setBaseOffset(QString newValue_)
{
	bool okFlag;
	auto doubleValue = newValue_.toDouble(&okFlag);
	if (okFlag)
	{
		ExpiryData newExpiryData = *pExpiry;
		newExpiryData.baseOffset = round(doubleValue * pExpiry->minTickMultiplier);
		InstrumentDataModel::getInstance().updateExpiry(newExpiryData);
	}
}

void ExpiryParameterSetting::ExpiryController::setVolOffset(QString newValue_)
{
	bool okFlag;
	auto doubleValue = newValue_.toDouble(&okFlag);
	if (okFlag)
	{
		ExpiryData newExpiryData = *pExpiry;
		newExpiryData.volOffset = round(doubleValue / 100 * DOUBLE_MULTIPLIER);
		InstrumentDataModel::getInstance().updateExpiry(newExpiryData);
	}
}

void ExpiryParameterSetting::ExpiryController::setSpreadManualMultiplier(QString newValue_)
{
	bool okFlag;
	auto doubleValue = newValue_.toDouble(&okFlag);
	if (okFlag && doubleValue > 0.0)
	{
		ExpiryData newExpiryData = *pExpiry;
		newExpiryData.spreadManualMultiplier = round(doubleValue * DOUBLE_MULTIPLIER);
		if (newExpiryData.spreadManualMultiplier < 0)
		{
			newExpiryData.spreadManualMultiplier = 0;
		}
		InstrumentDataModel::getInstance().updateExpiry(newExpiryData);
	}
}

void ExpiryParameterSetting::ExpiryController::plusBaseOffset(bool flag)
{
	ExpiryData newExpiryData = *pExpiry;
	newExpiryData.baseOffset += round(pUnderlyingController->baseOffsetStepNum * pExpiry->minTickMultiplier);
	InstrumentDataModel::getInstance().updateExpiry(newExpiryData);
}

void ExpiryParameterSetting::ExpiryController::minusBaseOffset(bool flag)
{
	ExpiryData newExpiryData = *pExpiry;
	newExpiryData.baseOffset -= round(pUnderlyingController->baseOffsetStepNum * pExpiry->minTickMultiplier);
	InstrumentDataModel::getInstance().updateExpiry(newExpiryData);
}

void ExpiryParameterSetting::ExpiryController::plusVolOffset(bool flag)
{
	ExpiryData newExpiryData = *pExpiry;
	newExpiryData.volOffset += round(pUnderlyingController->volOffsetStepNum / 100 * DOUBLE_MULTIPLIER);
	InstrumentDataModel::getInstance().updateExpiry(newExpiryData);
}

void ExpiryParameterSetting::ExpiryController::minusVolOffset(bool flag)
{
	ExpiryData newExpiryData = *pExpiry;
	newExpiryData.volOffset -= round(pUnderlyingController->volOffsetStepNum / 100 * DOUBLE_MULTIPLIER);
	InstrumentDataModel::getInstance().updateExpiry(newExpiryData);
}

void ExpiryParameterSetting::ExpiryController::plusSpreadManualMultiplier(bool flag)
{
	ExpiryData newExpiryData = *pExpiry;
	newExpiryData.spreadManualMultiplier += round(pUnderlyingController->spreadManualMultiplierStepNum * DOUBLE_MULTIPLIER);
	InstrumentDataModel::getInstance().updateExpiry(newExpiryData);
}

void ExpiryParameterSetting::ExpiryController::minusSpreadManualMultiplier(bool flag)
{
	ExpiryData newExpiryData = *pExpiry;
	newExpiryData.spreadManualMultiplier -= round(pUnderlyingController->spreadManualMultiplierStepNum * DOUBLE_MULTIPLIER);
	if (newExpiryData.spreadManualMultiplier < 0)
	{
		newExpiryData.spreadManualMultiplier = 0;
	}
	InstrumentDataModel::getInstance().updateExpiry(newExpiryData);
}

void ExpiryParameterSetting::ExpiryController::resetPanicModeMultiplier(bool flag)
{
	if (pExpiry->panicModeMultiplier != DOUBLE_MULTIPLIER)
	{
		ExpiryData newExpiryData = *pExpiry;
		newExpiryData.panicModeMultiplier = DOUBLE_MULTIPLIER;
		InstrumentDataModel::getInstance().updateExpiry(newExpiryData);
	}
}

ExpiryParameterSetting::ExpiryParameterSetting(QWidget *parent) : FramelessDialog(parent)
{
	initialize();

	connect(&InstrumentDataModel::getInstance(), &InstrumentDataModel::expiryDataUpdated, this, &ExpiryParameterSetting::onExpiryDataChange);
	connect(&InstrumentDataModel::getInstance(), &InstrumentDataModel::expiryDataChanged, this, &ExpiryParameterSetting::reset);
	connect(&InstrumentDataModel::getInstance(), &InstrumentDataModel::respondingdChanged, this, &ExpiryParameterSetting::reset);
}

void ExpiryParameterSetting::initialize()
{
	_mainLayout = new QVBoxLayout();

	//_noDataLabel = new QLabel("No expiry setting.", this);
	_tree = new QTreeWidget(this);
	_tree->setColumnCount(5);
	_tree->setHeaderLabels(QStringList() << "" << "BaseOffset" << "市场基差" << "VolOffset" << "Panic乘数" << "手动价差乘数");
	_tree->header()->setDefaultAlignment(Qt::AlignCenter);
	_tree->header()->setSectionResizeMode(QHeaderView::ResizeMode::Interactive);
	_tree->header()->setSectionsMovable(true);
	_tree->header()->setStretchLastSection(false);
	_tree->setAlternatingRowColors(true);

	//_mainLayout->addWidget(_noDataLabel);
	_mainLayout->addWidget(_tree);
	setLayout(_mainLayout);

	reset();
	
	setWindowTitle("期限参数设置");
	resize(630, 420);
}

void ExpiryParameterSetting::reset()
{
	_tree->clear();
	
	bool allHideFlag = true;
	auto& insModel = InstrumentDataModel::getInstance();
	auto& expiries = insModel.expiryData();
	auto size = expiries.size();
	_expiryDataTreeMap.clear(); 
	if (size > 1)
	{
		QMap<ExchangeId, QMap<QString, QVector<QDate> >>  continues;
		QMap<ExchangeId, QMap<QString, QMap<QDate, ExpiryController*>>> continuesTreeMap;
		QMap<ExchangeId, QMap<QString, QMap<QDate, ExpiryController*>>> respondingsTreeMap;
		for (int i = 1; i < size; ++i)
		{
			auto& expiry = expiries[i];
			auto expiryController = new ExpiryController();
			expiryController->pExpiry = expiry;

			if (!continues[expiry->exchangeId].contains(expiry->underlyingId))
			{
				continues[expiry->exchangeId][expiry->underlyingId] = insModel.getContinuousExpiryDateForUnderlying(expiry->exchangeId, expiry->underlyingId);
			}			
			_expiryDataTreeMap[expiry->exchangeId][expiry->underlyingId][expiry->expiryDate] = expiryController;
			if (continues[expiry->exchangeId][expiry->underlyingId].contains(expiry->expiryDate))
			{
				continuesTreeMap[expiry->exchangeId][expiry->underlyingId][expiry->expiryDate] = expiryController;
			}
			else {
				respondingsTreeMap[expiry->exchangeId][expiry->underlyingId][expiry->expiryDate] = expiryController;
			}
		}
		for (auto exchangeId : _expiryDataTreeMap.keys())
		{
			bool exchangeHideFlag = true;

			auto exchangeGroup = new QTreeWidgetItem(_tree);
			exchangeGroup->setText(0, ExchangeIdText[exchangeId]);
			_exchangeWidgets[exchangeId] = exchangeGroup;

			auto& exchangeMap = _expiryDataTreeMap[exchangeId];
			for (auto underlyingId : exchangeMap.keys())
			{
				bool underlyingHideFlag = true;

				//underlying层级
				bool underlyingInitialFlag = false;
				if (!_underlyingDataTreeMap.contains(exchangeId) || !_underlyingDataTreeMap[exchangeId].contains(underlyingId))
				{
					underlyingInitialFlag = true;
					_underlyingDataTreeMap[exchangeId][underlyingId] = new UnderlyingController();
				}
				auto underlyingShower = _underlyingDataTreeMap[exchangeId][underlyingId];
				//underlying层级初始化
				if (underlyingInitialFlag)
				{
					underlyingShower->exchangeId = exchangeId;
					underlyingShower->underlyingId = underlyingId;

					auto expiryDates = insModel.getExpiryDateForUnderlying(exchangeId, underlyingId);
					if (!expiryDates.size())
					{
						continue;
					}
					double baseMultiplier = 1.0 / insModel.getInstrumentForExpiry(exchangeId, underlyingId, expiryDates[0])[0].first->minTickMultiplier;

					underlyingShower->baseOffsetStepNum = baseMultiplier;
					underlyingShower->volOffsetStepNum = _defaultVolOffsetStep;
					underlyingShower->spreadManualMultiplierStepNum = _defaultSpreadManualMultiplierStep;
					
					underlyingShower->baseOffsetStep = new LineDisplayEditor(QString::number(underlyingShower->baseOffsetStepNum, 'f', 2), this);
					underlyingShower->volOffsetStep = new LineDisplayEditor(QString::number(underlyingShower->volOffsetStepNum, 'f', 2), this);
					underlyingShower->panicMultiplierResetButton = new NoFocusPushButton("R", this);
					underlyingShower->spreadManualMultiplierStep = new LineDisplayEditor(QString::number(underlyingShower->spreadManualMultiplierStepNum, 'f', 1), this);
					underlyingShower->spreadManualMultiplierMinus = new NoFocusPushButton("-", this);
					underlyingShower->spreadManualMultiplierPlus = new NoFocusPushButton("+", this);

					connect(underlyingShower->baseOffsetStep, &LineDisplayEditor::setValue, underlyingShower, &UnderlyingController::setBaseOffsetStep);
					connect(underlyingShower->baseOffsetStep, &LineDisplayEditor::recoverValue, underlyingShower, &UnderlyingController::recoverBaseOffsetStep);
					connect(underlyingShower->volOffsetStep, &LineDisplayEditor::setValue, underlyingShower, &UnderlyingController::setVolOffsetStep);
					connect(underlyingShower->volOffsetStep, &LineDisplayEditor::recoverValue, underlyingShower, &UnderlyingController::recoverVolOffsetStep);
					connect(underlyingShower->panicMultiplierResetButton, &NoFocusPushButton::clicked, underlyingShower, &UnderlyingController::resetPanicModeMultiplier);
					connect(underlyingShower->spreadManualMultiplierStep, &LineDisplayEditor::setValue, underlyingShower, &UnderlyingController::setSpreadManualMultiplierStep);
					connect(underlyingShower->spreadManualMultiplierStep, &LineDisplayEditor::recoverValue, underlyingShower, &UnderlyingController::recoverSpreadManualMultiplierStep);
					connect(underlyingShower->spreadManualMultiplierMinus, &NoFocusPushButton::clicked, underlyingShower, &UnderlyingController::minusSpreadManualMultiplier);
					connect(underlyingShower->spreadManualMultiplierPlus, &NoFocusPushButton::clicked, underlyingShower, &UnderlyingController::plusSpreadManualMultiplier);
				}

				//underlying行
				auto underlyingGroup = new QTreeWidgetItem(exchangeGroup);
				underlyingGroup->setText(0, underlyingId);
				_underlyingWidgets[exchangeId][underlyingId] = underlyingGroup;

				auto underlyingBaseOffsetWidget = new QWidget(this);
				auto underlyingBaseOffsetLayout = new QHBoxLayout(underlyingBaseOffsetWidget);
				underlyingBaseOffsetLayout->addStretch();
				//underlyingBaseOffsetLayout->addWidget(new QLabel("Step"));
				underlyingBaseOffsetLayout->addWidget(underlyingShower->baseOffsetStep);
				underlyingBaseOffsetLayout->addStretch();
				underlyingBaseOffsetLayout->setMargin(0);

				auto underlyingVolOffsetWidget = new QWidget(this);
				auto underlyingVolOffsetLayout = new QHBoxLayout(underlyingVolOffsetWidget);
				underlyingVolOffsetLayout->addStretch();
				//underlyingVolOffsetLayout->addWidget(new QLabel("Step"));
				underlyingVolOffsetLayout->addWidget(underlyingShower->volOffsetStep);
				underlyingVolOffsetLayout->addStretch();
				underlyingVolOffsetLayout->setMargin(0);

				auto underlyingPanicMultiplierResetWidget = new QWidget(this);
				auto underlyingPanicMultiplierResetLayout = new QHBoxLayout(underlyingPanicMultiplierResetWidget);
				underlyingPanicMultiplierResetLayout->addStretch();
				//underlyingPanicMultiplierResetLayout->addWidget(new QLabel("Reset"));
				underlyingPanicMultiplierResetLayout->addWidget(underlyingShower->panicMultiplierResetButton);
				underlyingPanicMultiplierResetLayout->addStretch();
				underlyingPanicMultiplierResetLayout->setMargin(0);

				auto underlyingSpreadManualMultiplierWidget = new QWidget(this);
				auto underlyingSpreadManualMultiplierLayout = new QHBoxLayout(underlyingSpreadManualMultiplierWidget);
				underlyingSpreadManualMultiplierLayout->addStretch();
				//underlyingSpreadManualMultiplierLayout->addWidget(new QLabel("Step"), 0, Qt::AlignCenter);
				underlyingSpreadManualMultiplierLayout->addWidget(underlyingShower->spreadManualMultiplierStep, 0, Qt::AlignCenter);
				underlyingSpreadManualMultiplierLayout->addWidget(underlyingShower->spreadManualMultiplierMinus, 0, Qt::AlignCenter);
				underlyingSpreadManualMultiplierLayout->addWidget(underlyingShower->spreadManualMultiplierPlus, 0, Qt::AlignCenter);
				underlyingSpreadManualMultiplierLayout->addStretch();
				underlyingSpreadManualMultiplierLayout->setMargin(0);
				
				_tree->setItemWidget(underlyingGroup, 1, underlyingBaseOffsetWidget);
				_tree->setItemWidget(underlyingGroup, 3, underlyingVolOffsetWidget);
				_tree->setItemWidget(underlyingGroup, 4, underlyingPanicMultiplierResetWidget);
				_tree->setItemWidget(underlyingGroup, 5, underlyingSpreadManualMultiplierWidget);

				QVector<QDate> continues = insModel.getContinuousExpiryDateForUnderlying(exchangeId, underlyingId);
				auto& underlyingMap = exchangeMap[underlyingId]; 
				QList<ExpiryController*> responds;
				for (auto shower : underlyingMap)
				{
					//expiry层级
					auto data = shower->pExpiry;

					if (!continues.contains(data->expiryDate))
					{
						responds << shower;
						continue;
					}



					//expiry层级初始化
					shower->pUnderlyingController = underlyingShower;

					//baseOffset
					shower->baseOffsetMinus = new NoFocusPushButton("-", this);
					shower->baseOffsetEdit = new LineDisplayEditor(QString::number((double)data->baseOffset / shower->pExpiry->minTickMultiplier, 'f', 2), this);
					shower->baseOffsetPlus = new NoFocusPushButton("+", this);

					connect(shower->baseOffsetEdit, &LineDisplayEditor::setValue, shower, &ExpiryController::setBaseOffset);
					connect(shower->baseOffsetEdit, &LineDisplayEditor::recoverValue, shower, &ExpiryController::recoverBaseOffset);
					connect(shower->baseOffsetMinus, &QPushButton::clicked, shower, &ExpiryController::minusBaseOffset);
					connect(shower->baseOffsetPlus, &QPushButton::clicked, shower, &ExpiryController::plusBaseOffset);

					//impliedBaseOffset
					{
						shower->impliedBaseOffsetLabel = new QLabel(QString::number((double)data->impliedBaseOffset / DOUBLE_MULTIPLIER, 'f', 2), this);
						shower->impliedBaseOffsetLabel->setFixedWidth(40);
						shower->impliedBaseOffsetLabel->setAlignment(Qt::AlignRight);
					}

					//volOffset
					shower->volOffsetMinus = new NoFocusPushButton("-", this);
					shower->volOffsetEdit = new LineDisplayEditor(QString::number((double)data->volOffset * 100 / DOUBLE_MULTIPLIER, 'f', 2), this);
					shower->volOffsetPlus = new NoFocusPushButton("+", this);

					connect(shower->volOffsetEdit, &LineDisplayEditor::setValue, shower, &ExpiryController::setVolOffset);
					connect(shower->volOffsetEdit, &LineDisplayEditor::recoverValue, shower, &ExpiryController::recoverVolOffset);
					connect(shower->volOffsetMinus, &QPushButton::clicked, shower, &ExpiryController::minusVolOffset);
					connect(shower->volOffsetPlus, &QPushButton::clicked, shower, &ExpiryController::plusVolOffset);

					//panicModelMultiplier
					{
						int digitNum = 1;
						auto panicModeMultiplier = data->panicModeMultiplier;
						if (panicModeMultiplier % 10) digitNum = 4;
						else if (panicModeMultiplier % 100) digitNum = 3;
						else if (panicModeMultiplier % 1000) digitNum = 2;
						shower->panicModeMultiplierLabel = new LineDisplayEditor(QString::number((double)panicModeMultiplier / DOUBLE_MULTIPLIER, 'f', digitNum), this);
						if (panicModeMultiplier > DOUBLE_MULTIPLIER)
						{
							shower->panicModeMultiplierLabel->setStyleSheet("background-color:rgba(255,0,0,0.5)");
						}
						else
						{
							shower->panicModeMultiplierLabel->setStyleSheet("background-color:white");
						}
						shower->panicModeMultiplierLabel->setFixedWidth(40);
						shower->panicModeMultiplierLabel->setAlignment(Qt::AlignRight);
						shower->resetPanicMultiplierButton = new NoFocusPushButton("R", this);
						connect(shower->resetPanicMultiplierButton, &NoFocusPushButton::clicked, shower, &ExpiryController::resetPanicModeMultiplier);
					}

					//spreadManualMultiplier
					{
						shower->spreadManualMultiplierMinus = new NoFocusPushButton("-", this);
						int digitNum = 1;
						auto spreadManualMultiplier = data->spreadManualMultiplier;
						if (spreadManualMultiplier % 10) digitNum = 4;
						else if (spreadManualMultiplier % 100) digitNum = 3;
						else if (spreadManualMultiplier % 1000) digitNum = 2;
						shower->spreadManualMultiplierEdit = new LineDisplayEditor(QString::number((double)spreadManualMultiplier / DOUBLE_MULTIPLIER, 'f', digitNum), this);
						if (spreadManualMultiplier > DOUBLE_MULTIPLIER)
						{
							shower->spreadManualMultiplierEdit->setStyleSheet("background-color:rgba(255,0,0,0.5)");
						}
						else if (spreadManualMultiplier < DOUBLE_MULTIPLIER)
						{
							shower->spreadManualMultiplierEdit->setStyleSheet("background-color:rgba(0,255,0,0.5)");
						}
						else
						{
							shower->spreadManualMultiplierEdit->setStyleSheet("background-color:white");
						}
						shower->spreadManualMultiplierPlus = new NoFocusPushButton("+", this);

						connect(shower->spreadManualMultiplierEdit, &LineDisplayEditor::setValue, shower, &ExpiryController::setSpreadManualMultiplier);
						connect(shower->spreadManualMultiplierEdit, &LineDisplayEditor::recoverValue, shower, &ExpiryController::recoverSpreadManualMultiplier);
						connect(shower->spreadManualMultiplierMinus, &QPushButton::clicked, shower, &ExpiryController::minusSpreadManualMultiplier);
						connect(shower->spreadManualMultiplierPlus, &QPushButton::clicked, shower, &ExpiryController::plusSpreadManualMultiplier);
					}

					//expiry行
					auto expiryGroup = new QTreeWidgetItem(underlyingGroup);
					expiryGroup->setText(0, data->expiryDate.toString("yyyy-MM-dd"));
					_expiryWidgets[exchangeId][underlyingId][data->expiryDate] = expiryGroup;
	
					auto expiryBaseOffsetWidget = new QWidget(this);
					auto expiryBaseOffsetLayout = new QHBoxLayout(expiryBaseOffsetWidget);
					expiryBaseOffsetLayout->addWidget(new QLabel(" ", this));
					expiryBaseOffsetLayout->addWidget(shower->baseOffsetMinus);
					expiryBaseOffsetLayout->addWidget(shower->baseOffsetEdit);
					expiryBaseOffsetLayout->addWidget(shower->baseOffsetPlus);
					expiryBaseOffsetLayout->addWidget(new QLabel(" ", this));
					expiryBaseOffsetLayout->setMargin(0);

					auto expiryImpliedBaseOffsetWidget = new QWidget(this);
					auto expiryImpliedBaseOffsetLayout = new QHBoxLayout(expiryImpliedBaseOffsetWidget);
					expiryImpliedBaseOffsetLayout->addWidget(new QLabel(" ", this));
					expiryImpliedBaseOffsetLayout->addWidget(shower->impliedBaseOffsetLabel);
					expiryImpliedBaseOffsetLayout->addWidget(new QLabel(" ", this));
					expiryImpliedBaseOffsetLayout->setMargin(0);

					auto expiryVolOffsetWidget = new QWidget(this);
					auto expiryVolOffsetLayout = new QHBoxLayout(expiryVolOffsetWidget);
					expiryVolOffsetLayout->addWidget(new QLabel(" ", this));
					expiryVolOffsetLayout->addWidget(shower->volOffsetMinus);
					expiryVolOffsetLayout->addWidget(shower->volOffsetEdit);
					expiryVolOffsetLayout->addWidget(shower->volOffsetPlus);
					expiryVolOffsetLayout->addWidget(new QLabel(" ", this));
					expiryVolOffsetLayout->setMargin(0);

					auto expiryPanicModeMultiplierWidget = new QWidget(this);
					auto expiryPanicModeMultiplierLayout = new QHBoxLayout(expiryPanicModeMultiplierWidget);
					expiryPanicModeMultiplierLayout->addWidget(new QLabel(" ", this));
					expiryPanicModeMultiplierLayout->addWidget(shower->panicModeMultiplierLabel);
					expiryPanicModeMultiplierLayout->addWidget(shower->resetPanicMultiplierButton);
					expiryPanicModeMultiplierLayout->addWidget(new QLabel(" ", this));
					expiryPanicModeMultiplierLayout->setMargin(0);

					auto expirySpreadManualMultiplierWidget = new QWidget(this);
					auto expirySpreadManualMultiplierLayout = new QHBoxLayout(expirySpreadManualMultiplierWidget);
					expirySpreadManualMultiplierLayout->addWidget(new QLabel(" ", this));
					expirySpreadManualMultiplierLayout->addWidget(shower->spreadManualMultiplierMinus);
					expirySpreadManualMultiplierLayout->addWidget(shower->spreadManualMultiplierEdit);
					expirySpreadManualMultiplierLayout->addWidget(shower->spreadManualMultiplierPlus);
					expirySpreadManualMultiplierLayout->addWidget(new QLabel(" ", this));
					expirySpreadManualMultiplierLayout->setMargin(0);

					_tree->setItemWidget(expiryGroup, 1, expiryBaseOffsetWidget);
					_tree->setItemWidget(expiryGroup, 2, expiryImpliedBaseOffsetWidget);
					_tree->setItemWidget(expiryGroup, 3, expiryVolOffsetWidget);
					_tree->setItemWidget(expiryGroup, 4, expiryPanicModeMultiplierWidget);
					_tree->setItemWidget(expiryGroup, 5, expirySpreadManualMultiplierWidget);
					
					if (data->isDeleted)
					{
						expiryGroup->setHidden(true);
					}
					else
					{
						exchangeHideFlag = false;
						underlyingHideFlag = false;
						allHideFlag = false;
					}
				}

				if (!responds.isEmpty())
				{
					QTreeWidgetItem* _respondings 
						= new QTreeWidgetItem(underlyingGroup, QStringList() << tr("<Respondings>")); 
					for (auto shower : responds)
					{
						//expiry层级
						auto data = shower->pExpiry;  

						//expiry层级初始化
						shower->pUnderlyingController = underlyingShower;

						//baseOffset
						shower->baseOffsetMinus = new NoFocusPushButton("-", this);
						shower->baseOffsetEdit = new LineDisplayEditor(QString::number((double)data->baseOffset / shower->pExpiry->minTickMultiplier, 'f', 2), this);
						shower->baseOffsetPlus = new NoFocusPushButton("+", this);

						connect(shower->baseOffsetEdit, &LineDisplayEditor::setValue, shower, &ExpiryController::setBaseOffset);
						connect(shower->baseOffsetEdit, &LineDisplayEditor::recoverValue, shower, &ExpiryController::recoverBaseOffset);
						connect(shower->baseOffsetMinus, &QPushButton::clicked, shower, &ExpiryController::minusBaseOffset);
						connect(shower->baseOffsetPlus, &QPushButton::clicked, shower, &ExpiryController::plusBaseOffset);

						//impliedBaseOffset
						{
							shower->impliedBaseOffsetLabel = new QLabel(QString::number((double)data->impliedBaseOffset / DOUBLE_MULTIPLIER, 'f', 2), this);
							shower->impliedBaseOffsetLabel->setFixedWidth(40);
							shower->impliedBaseOffsetLabel->setAlignment(Qt::AlignRight);
						}

						//volOffset
						shower->volOffsetMinus = new NoFocusPushButton("-", this);
						shower->volOffsetEdit = new LineDisplayEditor(QString::number((double)data->volOffset * 100 / DOUBLE_MULTIPLIER, 'f', 2), this);
						shower->volOffsetPlus = new NoFocusPushButton("+", this);

						connect(shower->volOffsetEdit, &LineDisplayEditor::setValue, shower, &ExpiryController::setVolOffset);
						connect(shower->volOffsetEdit, &LineDisplayEditor::recoverValue, shower, &ExpiryController::recoverVolOffset);
						connect(shower->volOffsetMinus, &QPushButton::clicked, shower, &ExpiryController::minusVolOffset);
						connect(shower->volOffsetPlus, &QPushButton::clicked, shower, &ExpiryController::plusVolOffset);

						//panicModelMultiplier
						{
							int digitNum = 1;
							auto panicModeMultiplier = data->panicModeMultiplier;
							if (panicModeMultiplier % 10) digitNum = 4;
							else if (panicModeMultiplier % 100) digitNum = 3;
							else if (panicModeMultiplier % 1000) digitNum = 2;
							shower->panicModeMultiplierLabel = new LineDisplayEditor(QString::number((double)panicModeMultiplier / DOUBLE_MULTIPLIER, 'f', digitNum), this);
							if (panicModeMultiplier > DOUBLE_MULTIPLIER)
							{
								shower->panicModeMultiplierLabel->setStyleSheet("background-color:rgba(255,0,0,0.5)");
							}
							else
							{
								shower->panicModeMultiplierLabel->setStyleSheet("background-color:white");
							}
							shower->panicModeMultiplierLabel->setFixedWidth(40);
							shower->panicModeMultiplierLabel->setAlignment(Qt::AlignRight);
							shower->resetPanicMultiplierButton = new NoFocusPushButton("R", this);
							connect(shower->resetPanicMultiplierButton, &NoFocusPushButton::clicked, shower, &ExpiryController::resetPanicModeMultiplier);
						}

						//spreadManualMultiplier
						{
							shower->spreadManualMultiplierMinus = new NoFocusPushButton("-", this);
							int digitNum = 1;
							auto spreadManualMultiplier = data->spreadManualMultiplier;
							if (spreadManualMultiplier % 10) digitNum = 4;
							else if (spreadManualMultiplier % 100) digitNum = 3;
							else if (spreadManualMultiplier % 1000) digitNum = 2;
							shower->spreadManualMultiplierEdit = new LineDisplayEditor(QString::number((double)spreadManualMultiplier / DOUBLE_MULTIPLIER, 'f', digitNum), this);
							if (spreadManualMultiplier > DOUBLE_MULTIPLIER)
							{
								shower->spreadManualMultiplierEdit->setStyleSheet("background-color:rgba(255,0,0,0.5)");
							}
							else if (spreadManualMultiplier < DOUBLE_MULTIPLIER)
							{
								shower->spreadManualMultiplierEdit->setStyleSheet("background-color:rgba(0,255,0,0.5)");
							}
							else
							{
								shower->spreadManualMultiplierEdit->setStyleSheet("background-color:white");
							}
							shower->spreadManualMultiplierPlus = new NoFocusPushButton("+", this);

							connect(shower->spreadManualMultiplierEdit, &LineDisplayEditor::setValue, shower, &ExpiryController::setSpreadManualMultiplier);
							connect(shower->spreadManualMultiplierEdit, &LineDisplayEditor::recoverValue, shower, &ExpiryController::recoverSpreadManualMultiplier);
							connect(shower->spreadManualMultiplierMinus, &QPushButton::clicked, shower, &ExpiryController::minusSpreadManualMultiplier);
							connect(shower->spreadManualMultiplierPlus, &QPushButton::clicked, shower, &ExpiryController::plusSpreadManualMultiplier);
						}

						//expiry行
						auto expiryGroup = new QTreeWidgetItem(_respondings);
						expiryGroup->setText(0, data->expiryDate.toString("yyyy-MM-dd"));
						_expiryWidgets[exchangeId][underlyingId][data->expiryDate] = expiryGroup;

						auto expiryBaseOffsetWidget = new QWidget(this);
						auto expiryBaseOffsetLayout = new QHBoxLayout(expiryBaseOffsetWidget);
						expiryBaseOffsetLayout->addWidget(new QLabel(" ", this));
						expiryBaseOffsetLayout->addWidget(shower->baseOffsetMinus);
						expiryBaseOffsetLayout->addWidget(shower->baseOffsetEdit);
						expiryBaseOffsetLayout->addWidget(shower->baseOffsetPlus);
						expiryBaseOffsetLayout->addWidget(new QLabel(" ", this));
						expiryBaseOffsetLayout->setMargin(0);

						auto expiryImpliedBaseOffsetWidget = new QWidget(this);
						auto expiryImpliedBaseOffsetLayout = new QHBoxLayout(expiryImpliedBaseOffsetWidget);
						expiryImpliedBaseOffsetLayout->addWidget(new QLabel(" ", this));
						expiryImpliedBaseOffsetLayout->addWidget(shower->impliedBaseOffsetLabel);
						expiryImpliedBaseOffsetLayout->addWidget(new QLabel(" ", this));
						expiryImpliedBaseOffsetLayout->setMargin(0);

						auto expiryVolOffsetWidget = new QWidget(this);
						auto expiryVolOffsetLayout = new QHBoxLayout(expiryVolOffsetWidget);
						expiryVolOffsetLayout->addWidget(new QLabel(" ", this));
						expiryVolOffsetLayout->addWidget(shower->volOffsetMinus);
						expiryVolOffsetLayout->addWidget(shower->volOffsetEdit);
						expiryVolOffsetLayout->addWidget(shower->volOffsetPlus);
						expiryVolOffsetLayout->addWidget(new QLabel(" ", this));
						expiryVolOffsetLayout->setMargin(0);

						auto expiryPanicModeMultiplierWidget = new QWidget(this);
						auto expiryPanicModeMultiplierLayout = new QHBoxLayout(expiryPanicModeMultiplierWidget);
						expiryPanicModeMultiplierLayout->addWidget(new QLabel(" ", this));
						expiryPanicModeMultiplierLayout->addWidget(shower->panicModeMultiplierLabel);
						expiryPanicModeMultiplierLayout->addWidget(shower->resetPanicMultiplierButton);
						expiryPanicModeMultiplierLayout->addWidget(new QLabel(" ", this));
						expiryPanicModeMultiplierLayout->setMargin(0);

						auto expirySpreadManualMultiplierWidget = new QWidget(this);
						auto expirySpreadManualMultiplierLayout = new QHBoxLayout(expirySpreadManualMultiplierWidget);
						expirySpreadManualMultiplierLayout->addWidget(new QLabel(" ", this));
						expirySpreadManualMultiplierLayout->addWidget(shower->spreadManualMultiplierMinus);
						expirySpreadManualMultiplierLayout->addWidget(shower->spreadManualMultiplierEdit);
						expirySpreadManualMultiplierLayout->addWidget(shower->spreadManualMultiplierPlus);
						expirySpreadManualMultiplierLayout->addWidget(new QLabel(" ", this));
						expirySpreadManualMultiplierLayout->setMargin(0);

						_tree->setItemWidget(expiryGroup, 1, expiryBaseOffsetWidget);
						_tree->setItemWidget(expiryGroup, 2, expiryImpliedBaseOffsetWidget);
						_tree->setItemWidget(expiryGroup, 3, expiryVolOffsetWidget);
						_tree->setItemWidget(expiryGroup, 4, expiryPanicModeMultiplierWidget);
						_tree->setItemWidget(expiryGroup, 5, expirySpreadManualMultiplierWidget);

						if (data->isDeleted)
						{
							expiryGroup->setHidden(true);
						}
						else
						{
							exchangeHideFlag = false;
							underlyingHideFlag = false;
							allHideFlag = false;
						}
					}
				}



				if (underlyingHideFlag)
				{
					underlyingGroup->setHidden(true);
				}
			}
			if (exchangeHideFlag)
			{
				exchangeGroup->setHidden(true);
			}
		}
		 
		_tree->expandAll();
		 
	}
	//if (allHideFlag)
	//{
	//	_noDataLabel->show();
	//}
	//else
	//{
	//	_noDataLabel->hide();
	_tree->header()->setSectionResizeMode(QHeaderView::ResizeToContents);
//	_tree->expandAll();
	//}
}

void ExpiryParameterSetting::onExpiryDataChange(ExchangeId exchangeId_, QString underlyingId_, QDate expDate_, ExpiryDataFields field_)
{
	auto& shower = _expiryDataTreeMap[exchangeId_][underlyingId_][expDate_];
	if (shower->pExpiry)
	{
		auto data = shower->pExpiry;
		switch (field_)
		{
		case ExpiryDataFields::ISDELETED:
			reset();
			break;
		case ExpiryDataFields::BASEOFFSET:
			shower->baseOffsetEdit->setText(QString::number((double)data->baseOffset / data->minTickMultiplier, 'f', 2));
			break;
		case ExpiryDataFields::VOLOFFSET:
			shower->volOffsetEdit->setText(QString::number((double)data->volOffset * 100 / DOUBLE_MULTIPLIER, 'f', 2));
			break;
		case ExpiryDataFields::PANIC_MODE_MULTIPLIER:
		{
			int digitNum = 1;
			auto panicModeMultiplier = data->panicModeMultiplier;
			if (panicModeMultiplier % 10) digitNum = 4;
			else if (panicModeMultiplier % 100) digitNum = 3;
			else if (panicModeMultiplier % 1000) digitNum = 2;
			shower->panicModeMultiplierLabel->setText(QString::number((double)panicModeMultiplier / DOUBLE_MULTIPLIER, 'f', digitNum));
			if (panicModeMultiplier > DOUBLE_MULTIPLIER)
			{
				shower->panicModeMultiplierLabel->setStyleSheet("background-color:rgba(255,0,0,0.5)");
			}
			else
			{
				shower->panicModeMultiplierLabel->setStyleSheet("background-color:white");
			}
		}
			break;
		case ExpiryDataFields::SPREAD_MANUAL_MULTIPLIER:
		{
			int digitNum = 1;
			auto spreadManualMultiplier = data->spreadManualMultiplier;
			if (spreadManualMultiplier % 10) digitNum = 4;
			else if (spreadManualMultiplier % 100) digitNum = 3;
			else if (spreadManualMultiplier % 1000) digitNum = 2;
			shower->spreadManualMultiplierEdit->setText(QString::number((double)spreadManualMultiplier / DOUBLE_MULTIPLIER, 'f', digitNum));
			if (spreadManualMultiplier > DOUBLE_MULTIPLIER)
			{
				shower->spreadManualMultiplierEdit->setStyleSheet("background-color:rgba(255,0,0,0.5)");
			}
			else if (spreadManualMultiplier < DOUBLE_MULTIPLIER)
			{
				shower->spreadManualMultiplierEdit->setStyleSheet("background-color:rgba(0,255,0,0.5)");
			}
			else
			{
				shower->spreadManualMultiplierEdit->setStyleSheet("background-color:white");
			}
		}
		break;
		case ExpiryDataFields::IMPLIED_BASEOFFSET:
		{
			shower->impliedBaseOffsetLabel->setText(QString::number((double)data->impliedBaseOffset / DOUBLE_MULTIPLIER, 'f', 2));
		}
		break;
		default:
			break;
		}
	}
}
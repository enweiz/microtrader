#include "StrategyActiveActionDialog.h"

#include <QValidator>

using namespace std;

StrategyActiveActionDialog::StrategyActiveActionDialog(std::shared_ptr<StrategyData> pStrategy_, QWidget *parent)
	: EditStrategyParameterDialogBase(pStrategy_, parent)
{
	auto intValidator = new QIntValidator(this);
	auto doubleValidator = new QDoubleValidator(this);
	auto intValidator1 = new QIntValidator(this);
	intValidator1->setBottom(0);

	_verticalLayout = new QVBoxLayout(this);

	_paraTabs = new QTabWidget();
	_paraTabs->setTabPosition(QTabWidget::West);
	_verticalLayout->addWidget(_paraTabs);

	auto saveLayout = new QHBoxLayout();
	saveLayout->addStretch(3);
	savePushButton = new QPushButton("保存");
	saveLayout->addWidget(savePushButton, 0);
	saveLayout->addStretch(1);
	revertPushButton = new QPushButton("撤销");
	saveLayout->addWidget(revertPushButton, 0);
	_verticalLayout->addLayout(saveLayout);
	connect(savePushButton, &QPushButton::clicked,
		[this]()
	{
		_waitForSaveFlag = true;
		StrategyDataModel::getInstance().setParameter(*_pStrategy, getData());
	});
	connect(revertPushButton, &QPushButton::clicked, [this]() { setData(oldParameters, true); });
	setEditMode(false);

	auto paraTab1 = new QWidget();
	auto _formLayout1 = new QFormLayout(paraTab1);
	_paraTabs->addTab(paraTab1, "Offset");
	{
		auto editor = new EditModeLineEdit(this);
		editor->setValidator(intValidator);
		_formLayout1->addRow("Max Spread Threshold(快): ", editor);

		auto& newItem = _parameterItemMap[0];
		newItem.parameterEditor = editor;
		newItem.type = StrategyParameterEditorType::LineEdit;
		newItem.isQuickParameter = true;
	}
	{
		auto editor = new EditModeLineEdit(this);
		editor->setValidator(doubleValidator);
		_formLayout1->addRow("Vega Fade Lower Bound(快): ", editor);

		auto& newItem = _parameterItemMap[1];
		newItem.parameterEditor = editor;
		newItem.type = StrategyParameterEditorType::LineEdit;
		newItem.isQuickParameter = true;
	}
	{
		auto editor = new EditModeLineEdit(this);
		editor->setValidator(doubleValidator);
		_formLayout1->addRow("Vega Fade Upper Bound(快): ", editor);

		auto& newItem = _parameterItemMap[2];
		newItem.parameterEditor = editor;
		newItem.type = StrategyParameterEditorType::LineEdit;
		newItem.isQuickParameter = true;
	}
	{
		auto editor = new EditModeLineEdit(this);
		editor->setValidator(doubleValidator);
		_formLayout1->addRow("Max Vega Offset(快): ", editor);

		auto& newItem = _parameterItemMap[3];
		newItem.parameterEditor = editor;
		newItem.type = StrategyParameterEditorType::LineEdit;
		newItem.isQuickParameter = true;
	}
	EditModeLineEdit* targetDeltaLineEdit;
	{
		targetDeltaLineEdit = new EditModeLineEdit(this);
		targetDeltaLineEdit->setValidator(doubleValidator);
		_formLayout1->addRow("Target Delta(快): ", targetDeltaLineEdit);

		auto& newItem = _parameterItemMap[4];
		newItem.parameterEditor = targetDeltaLineEdit;
		newItem.type = StrategyParameterEditorType::LineEdit;
		newItem.isQuickParameter = true;
	}
	//{
	//	auto editor = new EditModeLineEdit(this);
	//	editor->setValidator(doubleValidator);
	//	_formLayout1->addRow("Target Vega(快): ", editor);

	//	auto& newItem = _parameterItemMap[5];
	//	newItem.parameterEditor = editor;
	//	newItem.type = StrategyParameterEditorType::LineEdit;
	//	newItem.isQuickParameter = true;
	//	newItem.needDisableWhenActive = true;
	//}

	auto paraTab2 = new QWidget();
	auto _formLayout2 = new QFormLayout(paraTab2);
	_paraTabs->addTab(paraTab2, "Fader");
	{
		auto editor = new EditModeCheckBox("Fade Base Spread?", this);
		_formLayout2->addRow(editor);

		auto& newItem = _parameterItemMap[29];
		newItem.parameterEditor = editor;
		newItem.type = StrategyParameterEditorType::CheckBox;
	}
	{
		auto editor = new EditModeCheckBox("Fade Vol Spread?", this);
		_formLayout2->addRow(editor);

		auto& newItem = _parameterItemMap[30];
		newItem.parameterEditor = editor;
		newItem.type = StrategyParameterEditorType::CheckBox;
	}
	{
		auto editor = new EditModeLineEdit(this);
		editor->setValidator(doubleValidator);
		_formLayout2->addRow("Self Pos. Weight(快): ", editor);

		auto& newItem = _parameterItemMap[6];
		newItem.parameterEditor = editor;
		newItem.type = StrategyParameterEditorType::LineEdit;
		newItem.isQuickParameter = true;
	}
	{
		auto editor = new EditModeLineEdit(this);
		editor->setValidator(doubleValidator);
		_formLayout2->addRow("Parity Pos. Weight(快): ", editor);

		auto& newItem = _parameterItemMap[7];
		newItem.parameterEditor = editor;
		newItem.type = StrategyParameterEditorType::LineEdit;
		newItem.isQuickParameter = true;
	}
	{
		auto editor = new EditModeLineEdit(this);
		editor->setValidator(doubleValidator);
		_formLayout2->addRow("Neighbor Pos. Weight(快): ", editor);

		auto& newItem = _parameterItemMap[8];
		newItem.parameterEditor = editor;
		newItem.type = StrategyParameterEditorType::LineEdit;
		newItem.isQuickParameter = true;
	}

	auto paraTab3 = new QWidget();
	auto _formLayout3 = new QFormLayout(paraTab3);
	_paraTabs->addTab(paraTab3, "Panic mode");
	{
		auto editor = new EditModeLineEdit(this);
		editor->setValidator(intValidator);
		_formLayout3->addRow("Panic Time Window(ms)(快): ", editor);

		auto& newItem = _parameterItemMap[9];
		newItem.parameterEditor = editor;
		newItem.type = StrategyParameterEditorType::LineEdit;
		newItem.isQuickParameter = true;
	}
	{
		auto editor = new EditModeLineEdit(this);
		editor->setValidator(doubleValidator);
		_formLayout3->addRow("Single Panic Multiplier(快): ", editor);

		auto& newItem = _parameterItemMap[10];
		newItem.parameterEditor = editor;
		newItem.type = StrategyParameterEditorType::LineEdit;
		newItem.isQuickParameter = true;
	}
	{
		auto editor = new EditModeLineEdit(this);
		editor->setValidator(intValidator);
		_formLayout3->addRow("Max Panic Times(快): ", editor);

		auto& newItem = _parameterItemMap[11];
		newItem.parameterEditor = editor;
		newItem.type = StrategyParameterEditorType::LineEdit;
		newItem.isQuickParameter = true;
	}
	{
		auto editor = new EditModeLineEdit(this);
		editor->setValidator(doubleValidator);
		_formLayout3->addRow("Panic Delta Chg.(快): ", editor);

		auto& newItem = _parameterItemMap[12];
		newItem.parameterEditor = editor;
		newItem.type = StrategyParameterEditorType::LineEdit;
		newItem.isQuickParameter = true;
	}
	{
		auto editor = new EditModeLineEdit(this);
		editor->setValidator(doubleValidator);
		_formLayout3->addRow("Panic Delta Ttl.(快): ", editor);

		auto& newItem = _parameterItemMap[13];
		newItem.parameterEditor = editor;
		newItem.type = StrategyParameterEditorType::LineEdit;
		newItem.isQuickParameter = true;
	}
	{
		auto editor = new EditModeLineEdit(this);
		editor->setValidator(doubleValidator);
		_formLayout3->addRow("Panic Vega Chg.(快): ", editor);

		auto& newItem = _parameterItemMap[14];
		newItem.parameterEditor = editor;
		newItem.type = StrategyParameterEditorType::LineEdit;
		newItem.isQuickParameter = true;
	}
	{
		auto editor = new EditModeLineEdit(this);
		editor->setValidator(doubleValidator);
		_formLayout3->addRow("Panic Vega Ttl.(快): ", editor);

		auto& newItem = _parameterItemMap[15];
		newItem.parameterEditor = editor;
		newItem.type = StrategyParameterEditorType::LineEdit;
		newItem.isQuickParameter = true;
	}

	auto paraTab4 = new QWidget();
	auto _formLayout4 = new QFormLayout(paraTab4);
	_paraTabs->addTab(paraTab4, "Hedge");
	EditModeCheckBox* autoHedgeCheckBox;
	{
		autoHedgeCheckBox = new EditModeCheckBox("Auto Hedge?", this);
		_formLayout4->addRow(autoHedgeCheckBox);

		auto& newItem = _parameterItemMap[27];
		newItem.parameterEditor = autoHedgeCheckBox;
		newItem.type = StrategyParameterEditorType::CheckBox;
	}
	EditModeCheckBox* hedgeToTargetCheckBox;
	{
		hedgeToTargetCheckBox = new EditModeCheckBox("Hedge to Target?", this);
		_formLayout4->addRow(hedgeToTargetCheckBox);

		auto& newItem = _parameterItemMap[28];
		newItem.parameterEditor = hedgeToTargetCheckBox;
		newItem.type = StrategyParameterEditorType::CheckBox;
		newItem.isQuickParameter = false;
	}
	EditModeLineEdit* maxHedgeTicksLineEdit;
	{
		maxHedgeTicksLineEdit = new EditModeLineEdit(this);
		maxHedgeTicksLineEdit->setValidator(intValidator);
		_formLayout4->addRow("Max Hedge Ticks(快): ", maxHedgeTicksLineEdit);

		auto& newItem = _parameterItemMap[16];
		newItem.parameterEditor = maxHedgeTicksLineEdit;
		newItem.type = StrategyParameterEditorType::LineEdit;
		newItem.isQuickParameter = true;
	}
	EditModeLineEdit* minDeltaLineEdit;
	{
		minDeltaLineEdit = new EditModeLineEdit(this);
		minDeltaLineEdit->setValidator(doubleValidator);
		_formLayout4->addRow("Min Delta(快): ", minDeltaLineEdit);

		auto& newItem = _parameterItemMap[17];
		newItem.parameterEditor = minDeltaLineEdit;
		newItem.type = StrategyParameterEditorType::LineEdit;
		newItem.isQuickParameter = true;
	}
	EditModeLineEdit* maxDeltaLineEdit;
	{
		maxDeltaLineEdit = new EditModeLineEdit(this);
		maxDeltaLineEdit->setValidator(doubleValidator);
		_formLayout4->addRow("Max Delta(快): ", maxDeltaLineEdit);

		auto& newItem = _parameterItemMap[18];
		newItem.parameterEditor = maxDeltaLineEdit;
		newItem.type = StrategyParameterEditorType::LineEdit;
		newItem.isQuickParameter = true;
	}


	EditModeCheckBox* hedgingTradeCheckBox;
	{
		hedgingTradeCheckBox = new EditModeCheckBox("gamma交易式对冲开关", this);
		_formLayout4->addRow(hedgingTradeCheckBox);

		auto& newItem = _parameterItemMap[39];
		newItem.parameterEditor = hedgingTradeCheckBox;
		newItem.type = StrategyParameterEditorType::CheckBox;
		newItem.isQuickParameter = false;
	}
	EditModeLineEdit* minTradeThresholdLineEdit;
	{
		minTradeThresholdLineEdit = new EditModeLineEdit(this);
		auto validator = new QDoubleValidator(this);
		validator->setBottom(0);
		minTradeThresholdLineEdit->setValidator(validator);
		_formLayout4->addRow("成交对冲阈值(快): ", minTradeThresholdLineEdit);

		auto& newItem = _parameterItemMap[40];
		newItem.parameterEditor = minTradeThresholdLineEdit;
		newItem.type = StrategyParameterEditorType::LineEdit;
		newItem.isQuickParameter = true;
	}

	auto paraTab5 = new QWidget();
	auto _formLayout5 = new QFormLayout(paraTab5);
	_paraTabs->addTab(paraTab5, "Detect");
	EditModeCheckBox* futureDetectCheckBox;
	{
		futureDetectCheckBox = new EditModeCheckBox("Future Detect?", this);
		_formLayout5->addRow(futureDetectCheckBox);

		auto& newItem = _parameterItemMap[31];
		newItem.parameterEditor = futureDetectCheckBox;
		newItem.type = StrategyParameterEditorType::CheckBox;
	}
	EditModeLineEdit* detectNumOfTicksLineEdit;
	{
		detectNumOfTicksLineEdit = new EditModeLineEdit(this);
		detectNumOfTicksLineEdit->setValidator(intValidator);
		_formLayout5->addRow("Detect Num Of Ticks(快): ", detectNumOfTicksLineEdit);

		auto& newItem = _parameterItemMap[19];
		newItem.parameterEditor = detectNumOfTicksLineEdit;
		newItem.type = StrategyParameterEditorType::LineEdit;
		newItem.isQuickParameter = true;
	}
	EditModeLineEdit* detectRequoteTimeLineEdit;
	{
		detectRequoteTimeLineEdit = new EditModeLineEdit(this);
		detectRequoteTimeLineEdit->setValidator(intValidator);
		_formLayout5->addRow("Detect Requote Time(ms)(快): ", detectRequoteTimeLineEdit);

		auto& newItem = _parameterItemMap[20];
		newItem.parameterEditor = detectRequoteTimeLineEdit;
		newItem.type = StrategyParameterEditorType::LineEdit;
		newItem.isQuickParameter = true;
	}

	connect(autoHedgeCheckBox, &EditModeCheckBox::clicked,
		[this, autoHedgeCheckBox, targetDeltaLineEdit, maxHedgeTicksLineEdit, minDeltaLineEdit, maxDeltaLineEdit
		, hedgeToTargetCheckBox, hedgingTradeCheckBox, minTradeThresholdLineEdit]()
	{
		auto flagChecked = autoHedgeCheckBox->isChecked();
		targetDeltaLineEdit->setEnabled(!flagChecked);
		maxHedgeTicksLineEdit->setEnabled(flagChecked);
		minDeltaLineEdit->setEnabled(flagChecked);
		maxDeltaLineEdit->setEnabled(flagChecked);
		hedgeToTargetCheckBox->setEnabled(flagChecked);

		hedgingTradeCheckBox->setEnabled(flagChecked);
		minTradeThresholdLineEdit->setEnabled(flagChecked);
	});
	connect(futureDetectCheckBox, &EditModeCheckBox::clicked,
		[this, futureDetectCheckBox, detectNumOfTicksLineEdit, detectRequoteTimeLineEdit]()
	{
		auto flagChecked = futureDetectCheckBox->isChecked();
		detectNumOfTicksLineEdit->setEnabled(flagChecked);
		detectRequoteTimeLineEdit->setEnabled(flagChecked);
	});

	auto paraTab6 = new QWidget();
	auto mainLayout = new QVBoxLayout(paraTab6);
	_paraTabs->addTab(paraTab6, "Active");
	{
		_activeFlagParameterIndex = 32;
		auto formLayout = new QFormLayout();
		{
			statusText = new QLabel("", this);
			statusText->setAutoFillBackground(true);
			statusText->setAlignment(Qt::AlignCenter);
			formLayout->addRow(statusText);
		}
		{
			auto editor = new EditModeCheckBox("隐蔽建仓模式?(快)", this);
			formLayout->addRow(editor);

			auto& newItem = _parameterItemMap[33];
			newItem.parameterEditor = editor;
			newItem.type = StrategyParameterEditorType::CheckBox;
			newItem.isQuickParameter = true;
		}
		{
			auto editor = new EditModeLineEdit(this);
			editor->setValidator(doubleValidator);
			formLayout->addRow("主动操作保护带宽(%)(快): ", editor);

			auto& newItem = _parameterItemMap[23];
			newItem.parameterEditor = editor;
			newItem.type = StrategyParameterEditorType::LineEdit;
			newItem.isQuickParameter = true;
		}
		{
			auto editor = new EditModeLineEdit(this);
			editor->setValidator(doubleValidator);
			formLayout->addRow("主动操作vol Max(%)(快): ", editor);

			auto& newItem = _parameterItemMap[25];
			newItem.parameterEditor = editor;
			newItem.type = StrategyParameterEditorType::LineEdit;
			newItem.isQuickParameter = true;
		}
		{
			auto editor = new EditModeLineEdit(this);
			editor->setValidator(doubleValidator);
			formLayout->addRow("主动操作vol Min(%)(快): ", editor);

			auto& newItem = _parameterItemMap[26];
			newItem.parameterEditor = editor;
			newItem.type = StrategyParameterEditorType::LineEdit;
			newItem.isQuickParameter = true;
		}
		{
			auto editor = new EditModeLineEdit(this);
			editor->setValidator(intValidator);
			formLayout->addRow("主动操作合约对数量(快): ", editor);

			auto& newItem = _parameterItemMap[24];
			newItem.parameterEditor = editor;
			newItem.type = StrategyParameterEditorType::LineEdit;
			newItem.isQuickParameter = true;
		}

		auto vegaLayout = new QGridLayout();
		vegaLayout->setSpacing(0);
		vegaLayout->addWidget(new QLabel("Vega初值"), 0, 0, Qt::AlignHCenter);
		vegaLayout->addWidget(new QLabel("Target Vega(快)"), 0, 2, Qt::AlignHCenter);
		vegaLayout->addWidget(new QLabel("Vega终值(快)"), 0, 5, Qt::AlignHCenter);
		vegaLayout->addWidget(new QLabel("Vega终值调整步长(快)"), 0, 7, Qt::AlignHCenter);
		{
			auto label = new QLabel("", this);
			label->setAlignment(Qt::AlignRight);
			label->setMargin(0);
			vegaLayout->addWidget(label, 1, 0);

			auto& newItem = _parameterItemMap[42];
			newItem.parameterEditor = label;
			newItem.type = StrategyParameterEditorType::Label;
			newItem.isShowOnlyParameter = true;
		}
		vegaLayout->addWidget(new QLabel("=>"), 1, 1);
		{
			auto editor = new EditModeLineEdit(this);
			editor->setValidator(doubleValidator);
			editor->setAlignment(Qt::AlignRight);
			vegaLayout->addWidget(editor, 1, 2);

			auto& newItem = _parameterItemMap[5];
			newItem.parameterEditor = editor;
			newItem.type = StrategyParameterEditorType::LineEdit;
			newItem.isQuickParameter = true;
			newItem.disableWhenActiving = true;
		}
		vegaLayout->addWidget(new QLabel("=>"), 1, 3);
		minusEndPushButton = new NoFocusPushButton("-", this);
		vegaLayout->addWidget(minusEndPushButton, 1, 4);
		EditModeLineEdit* endVegaLineEdit;
		{
			endVegaLineEdit = new EditModeLineEdit(this);
			endVegaLineEdit->setValidator(doubleValidator);
			endVegaLineEdit->setAlignment(Qt::AlignRight);
			vegaLayout->addWidget(endVegaLineEdit, 1, 5);

			auto& newItem = _parameterItemMap[22];
			newItem.parameterEditor = endVegaLineEdit;
			newItem.type = StrategyParameterEditorType::LineEdit;
			newItem.isQuickParameter = true;
			newItem.disableWhenActiving = true;
		}
		plusEndPushButton = new NoFocusPushButton("+", this);
		vegaLayout->addWidget(plusEndPushButton, 1, 6);
		adjustEndLineEdit = new QLineEdit("5000", this);
		adjustEndLineEdit->setValidator(doubleValidator);
		adjustEndLineEdit->setAlignment(Qt::AlignRight);
		vegaLayout->addWidget(adjustEndLineEdit, 1, 7);

		vegaLayout->setRowStretch(0, 1);
		vegaLayout->setRowStretch(1, 1);
		vegaLayout->setColumnStretch(0, 1);
		vegaLayout->setColumnStretch(1, 0);
		vegaLayout->setColumnStretch(2, 1);
		vegaLayout->setColumnStretch(3, 0);
		vegaLayout->setColumnStretch(4, 0);
		vegaLayout->setColumnStretch(5, 1);
		vegaLayout->setColumnStretch(6, 0);
		vegaLayout->setColumnStretch(7, 1);

		auto timeLayout = new QGridLayout();
		timeLayout->setSpacing(0);
		timeLayout->addWidget(new QLabel("总操作时间(s)"), 0, 0, Qt::AlignHCenter);
		timeLayout->addWidget(new QLabel("剩余时间(s)"), 0, 2, Qt::AlignHCenter);
		{
			auto editor = new EditModeLineEdit(this);
			editor->setValidator(intValidator);
			editor->setAlignment(Qt::AlignRight);
			timeLayout->addWidget(editor, 1, 0);

			auto& newItem = _parameterItemMap[21];
			newItem.parameterEditor = editor;
			newItem.type = StrategyParameterEditorType::LineEdit;
			newItem.isQuickParameter = true;
			newItem.disableWhenActiving = true;
		}
		timeLayout->addWidget(new QLabel("=>"), 1, 1);
		{
			auto label = new QLabel("", this);
			label->setAlignment(Qt::AlignRight);
			timeLayout->addWidget(label, 1, 2);

			auto& newItem = _parameterItemMap[41];
			newItem.parameterEditor = label;
			newItem.type = StrategyParameterEditorType::Label;
			newItem.isShowOnlyParameter = true;
		}

		timeLayout->setRowStretch(0, 1);
		timeLayout->setRowStretch(1, 1);
		timeLayout->setColumnStretch(0, 1);
		timeLayout->setColumnStretch(1, 0);
		timeLayout->setColumnStretch(2, 1);

		auto controlLayout = new QHBoxLayout();

		controlLayout->addStretch(3);
		startPushButton = new QPushButton("开始");
		controlLayout->addWidget(startPushButton, 0);
		controlLayout->addStretch(1);
		stopPushButton = new QPushButton("停止");
		controlLayout->addWidget(stopPushButton, 0);

		mainLayout->addLayout(formLayout);
		mainLayout->addWidget(new QLabel);
		mainLayout->addLayout(vegaLayout);
		mainLayout->addWidget(new QLabel);
		mainLayout->addLayout(timeLayout);
		mainLayout->addWidget(new QLabel);
		mainLayout->addLayout(controlLayout);
		mainLayout->addStretch(1);

		connect(minusEndPushButton, &NoFocusPushButton::clicked,
			[this, endVegaLineEdit]()
		{
			double adjustment = adjustEndLineEdit->text().toDouble();
			double endVega = endVegaLineEdit->text().toDouble();
			auto newEndVega = endVega - adjustment;
			endVegaLineEdit->setText(QString::number(newEndVega > 0 ? newEndVega : 0));
		});
		connect(plusEndPushButton, &NoFocusPushButton::clicked,
			[this, endVegaLineEdit]()
		{
			double adjustment = adjustEndLineEdit->text().toDouble();
			double endVega = endVegaLineEdit->text().toDouble();
			auto newEndVega = endVega + adjustment;
			endVegaLineEdit->setText(QString::number(newEndVega > 0 ? newEndVega : 0));
		});
		connect(startPushButton, &QPushButton::clicked, [this]() { StrategyDataModel::getInstance().setParameter(*_pStrategy, getData(true)); });
		connect(stopPushButton,  &QPushButton::clicked, [this]() { StrategyDataModel::getInstance().setParameter(*_pStrategy, getData(false)); });
	}
	 
	{ 
		// 0---37
		{
			// _autoAdjustTargetPositionFlag
			auto autoAdjustCheckBox = new EditModeCheckBox("Auto Adjust TargetPosition?", this);
			_formLayout1->addRow(autoAdjustCheckBox);

			auto& newItem = _parameterItemMap[34];
			newItem.parameterEditor = autoAdjustCheckBox;
			newItem.type = StrategyParameterEditorType::CheckBox;
			newItem.isQuickParameter = true;
		}

		{
			// _autoAdjustTargetPositionCycle
			auto editor = new EditModeLineEdit(this);
			editor->setValidator(intValidator1);
			_formLayout1->addRow("Auto Adjust TargetPosition Cycle: ", editor);

			auto& newItem = _parameterItemMap[35];
			newItem.parameterEditor = editor;
			newItem.type = StrategyParameterEditorType::LineEdit;
			newItem.isQuickParameter = true;
		}
		{
			// _autoAdjustTargetPositionCycle
			auto editor = new EditModeLineEdit(this);
			editor->setValidator(intValidator1);
			_formLayout2->addRow("Fader Volume Base: ", editor);

			auto& newItem = _parameterItemMap[36];
			newItem.parameterEditor = editor;
			newItem.type = StrategyParameterEditorType::LineEdit;
			newItem.isQuickParameter = true;
			newItem.isShowOnlyParameter = false;
		} 
		 
		{
			// _forwardVolumeFlag
			auto autoAdjustCheckBox = new EditModeCheckBox("Use Forward Volume Base?", this);
			_formLayout2->addRow(autoAdjustCheckBox);

			auto& newItem = _parameterItemMap[38];
			newItem.parameterEditor = autoAdjustCheckBox;
			newItem.type = StrategyParameterEditorType::CheckBox;
			newItem.isQuickParameter = true;
		}
		{
			// _parityForwardBaseVolume
			auto editor = new EditModeLineEdit(this);
			editor->setValidator(intValidator1);
			_formLayout2->addRow("Forward Volume Base: ", editor);

			auto& newItem = _parameterItemMap[37];
			newItem.parameterEditor = editor;
			newItem.type = StrategyParameterEditorType::LineEdit;
			newItem.isQuickParameter = true;
			newItem.isShowOnlyParameter = false;
		}

	}
}

void StrategyActiveActionDialog::setData(QStringList params_, StrategyTypeId type_, QStringList paramNames_)
{
	return setData(params_);
}

void StrategyActiveActionDialog::setData(QStringList params_, StrategyTypeId type_, QStringList paramNames_, bool enforceRefresh_)
{
	return setData(params_, enforceRefresh_);
}

void StrategyActiveActionDialog::setData(QStringList parameters, bool enforceFlag, bool resetFlag)
{
	oldParameters = parameters;
	bool oldActiving = isActiving;
	isActiving = parameters[_activeFlagParameterIndex].toInt();

	for (int i = 0; i < parameters.size(); ++i)
	{
		auto& item = _parameterItemMap[i];
		auto editor = item.parameterEditor;
		if (!editor) continue;

		editor->setEnabled((item.isQuickParameter || _pStrategy->status != StrategyStatus::STARTED)
			&& (!item.disableWhenActiving || !isActiving)
			&& !item.isShowOnlyParameter);
		if (!editor->isEnabled() || !initFlag || resetFlag || _waitForSaveFlag || enforceFlag)
		{
			switch (item.type)
			{
			case StrategyParameterEditorType::LineEdit:
				static_cast<EditModeLineEdit*>(editor)->setData(parameters[i]);
				break;
			case StrategyParameterEditorType::CheckBox:
				static_cast<EditModeCheckBox*>(editor)->setCond(parameters[i].toInt());
				break;
			case StrategyParameterEditorType::Label:
				static_cast<QLabel*>(editor)->setText(parameters[i]);
				break;
			default:
				break;
			}
		}
	}

	if (oldActiving != isActiving || !initFlag)
	{
		if (isActiving)
		{
			QPalette palette;
			QColor green = Qt::green;
			green.setAlphaF(0.5);
			palette.setColor(QPalette::Background, green);

			statusText->setText("Strategy " + _pStrategy->comments + " is activing");
			statusText->setPalette(palette);
		}
		else
		{
			QPalette palette;
			QColor red = Qt::red;
			red.setAlphaF(0.5);
			palette.setColor(QPalette::Background, red);

			statusText->setText("Strategy " + _pStrategy->comments + " is NOT activing");
			statusText->setPalette(palette);
		}
	}

	startPushButton->setEnabled(!isActiving && _pStrategy->status == StrategyStatus::STARTED);
	stopPushButton->setEnabled(isActiving && _pStrategy->status == StrategyStatus::STARTED);
	minusEndPushButton->setEnabled(!isActiving);
	plusEndPushButton->setEnabled(!isActiving);

	initFlag = true;
	if (_waitForSaveFlag)
	{
		_waitForSaveFlag = false;
		_editMode = false;
		setEditMode(false);
	}
}

void StrategyActiveActionDialog::setEditMode(bool flag)
{
	_editMode = flag;
	savePushButton->setEnabled(_editMode);
	revertPushButton->setEnabled(_editMode);
}

QString StrategyActiveActionDialog::getData() const
{
	return getData(isActiving);
}

QString StrategyActiveActionDialog::getData(bool isActive) const
{
	QString ret;
	QTextStream ss(&ret);
	for (int i = 0; i < _parameterItemMap.size() + 1; ++i)
	{
		if (i == _activeFlagParameterIndex)
		{
			ss << isActive << INNER_LEVEL_1_DELIMINATOR;
		}
		else
		{
			auto& item = _parameterItemMap[i];
			switch (item.type)
			{
			case StrategyParameterEditorType::LineEdit:
				ss << static_cast<EditModeLineEdit*>(item.parameterEditor)->text() << INNER_LEVEL_1_DELIMINATOR;
				break;
			case StrategyParameterEditorType::CheckBox:
				ss << QString::number(static_cast<EditModeCheckBox*>(item.parameterEditor)->isChecked()) << INNER_LEVEL_1_DELIMINATOR;
				break;
			default:
				ss << INNER_LEVEL_1_DELIMINATOR;
			}
		}
	}
	return ret;
}

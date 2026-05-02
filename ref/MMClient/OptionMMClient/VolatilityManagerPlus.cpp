#include "VolatilityManagerPlus.h"
#include "InstrumentDataModel.h"

#include <QMessageBox>
#include <QMenu>

using namespace std;

VolatilityManagerPlus::VolatilityManagerPlus(QWidget *parent)
	: QWidget(parent)
{
	initialize();
}

QString VolatilityManagerPlus::getUnderlying()
{
	return _underlyingComboBox->currentText();
}

bool VolatilityManagerPlus::isShowBackup() {
	if (_showBackupCurveAction) {
		return _showBackupCurveAction->isChecked();
	}
	return false;
}

void VolatilityManagerPlus::setShowBackup(bool bShow) {
	if (_showBackupCurveAction) {
		_showBackupCurveAction->setChecked(bShow); 
		emit _showBackupCurveAction->triggered(bShow);
	}
}

void VolatilityManagerPlus::setUnderlying(QString underlying_)
{
	auto& insModel = InstrumentDataModel::getInstance();
	auto exchanges = insModel.getExchanges();
	for (auto exchange : exchanges)
	{
		auto underlyings = insModel.getUnderlyingsForExchange(exchange);
		for (auto underlying : underlyings)
		{
			if (underlying == underlying_)
			{
				_exchangeComboBox->setCurrentText(ExchangeIdText[exchange]);
				_underlyingComboBox->setCurrentText(underlying);
			}
		}
	}
}

void VolatilityManagerPlus::createActionPushButton()
{
	auto actionMenu = new QMenu(this);
	_onlyContinuousAction = new QAction("Only Continuous", actionMenu);
	_onlyContinuousAction->setCheckable(true);
	_onlyContinuousAction->setChecked(true);
	connect(_onlyContinuousAction, &QAction::triggered
		, this, &VolatilityManagerPlus::onOnlyContinuous);
	actionMenu->addAction(_onlyContinuousAction); 

	_showBackupCurveAction = new QAction("Backup Curves", actionMenu);
	_showBackupCurveAction->setCheckable(true);
	_showBackupCurveAction->setChecked(false);
	connect(_showBackupCurveAction, &QAction::triggered
		, &VolatilityManagerModel::getInstance(), &VolatilityManagerModel::onShowBackUp);
	actionMenu->addAction(_showBackupCurveAction);

	_actionButton = new QPushButton("Actions", this);
	_actionButton->setMenu(actionMenu);
	_actionButton->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
}
void VolatilityManagerPlus::initialize()
{
	//setMinimumSize({ 1000, 800 });
	setWindowTitle("Volatility Manager");
	_horizontalLayout = make_shared<QHBoxLayout>();
	_exchangeLabel = make_shared<QLabel>("Exchange:");
	_exchangeComboBox = make_shared<QComboBox>();
	_underlyingLabel = make_shared<QLabel>("Underlying:");
	_underlyingComboBox = make_shared<QComboBox>();
	_verticalLayout = std::make_shared<QVBoxLayout>();
	_rescaleAllPushButton = new QPushButton("Rescale All", this);  
	createActionPushButton();
	   

	_parameterDisplayPushButton = new QToolButton();
	_parameterDisplayPushButton->setIcon(QIcon(":/Icon/sidebar.png"));
	_parameterDisplayPushButton->setIconSize(QSize(20, 20));
	_parameterDisplayPushButton->setCheckable(true);
	//_parameterDisplayPushButton->setChecked(true);
	connect(_parameterDisplayPushButton, &QPushButton::clicked, this, &VolatilityManagerPlus::onParameterDisplay);

	_globalEditPushButton = new QPushButton("Edit", this); _globalEditPushButton->setMaximumWidth(60);
	_globalSavePushButton = new QPushButton("Save", this); _globalSavePushButton->setMaximumWidth(60);
	_globalDiscardPushButton = new QPushButton("Discard", this); _globalDiscardPushButton->setMaximumWidth(60);
	//_globalEditPushButton->hide();
	//_globalSavePushButton->hide();
	//_globalDiscardPushButton->hide();

	auto exchanges = InstrumentDataModel::getInstance().getExchanges();
	for (auto exchange : exchanges)
	{
		_exchangeComboBox->insertItem(static_cast<int>(exchange), ExchangeIdText[exchange]);
	}
	_exchangeComboBox->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
	_exchangeComboBox->setEditable(false);
	  
	connect(_exchangeComboBox.get(), &QComboBox::currentTextChanged,
			this, &VolatilityManagerPlus::onResetUnderlyings);

	auto resetExchanges = [this]()
	{
		disconnect(_exchangeComboBox.get(), &QComboBox::currentTextChanged,
			this, &VolatilityManagerPlus::onResetUnderlyings);
		int index = 0;
		int currentIndex = 0;
		QString currentText = _exchangeComboBox->currentText();
		_exchangeComboBox->clear();
		for (auto exchange : InstrumentDataModel::getInstance().getExchanges())
		{
			auto text = ExchangeIdText[exchange];
			_exchangeComboBox->insertItem(static_cast<int>(exchange), text);
			if (text == currentText)
			{
				currentIndex = index;
			}
			++index;
		}
		_exchangeComboBox->setCurrentIndex(currentIndex);
		connect(_exchangeComboBox.get(), &QComboBox::currentTextChanged,
			this, &VolatilityManagerPlus::onResetUnderlyings);
		onResetUnderlyings(_exchangeComboBox->currentText());
	};
	auto onNewInstrument = [this](QModelIndex const& parent, int first, int last)
	{
		auto instruments = InstrumentDataModel::getInstance().data();
		for (int i = first; i <= last; ++i)
		{
			auto pInstrument = instruments[i];
			if (pInstrument->instrumentType == InstrumentType::Options)
			{
				if (_exchangeComboBox->findText(ExchangeIdText[pInstrument->exchangeId]) < 0)
					_exchangeComboBox->addItem(ExchangeIdText[pInstrument->exchangeId]);
				if (_currentSurfaceWidget)
					_currentSurfaceWidget->onNewInstrument(instruments[i]);
			}
		}
	};
	connect(&InstrumentDataModel::getInstance(), &InstrumentDataModel::modelReset, resetExchanges);
	connect(&InstrumentDataModel::getInstance(), &InstrumentDataModel::rowsInserted, onNewInstrument);
	connect(&InstrumentDataModel::getInstance(), &InstrumentDataModel::rowsRemoved, resetExchanges);

	auto underlyings = InstrumentDataModel::getInstance().getUnderlyingsForExchange(ExchangeIdText.key(_exchangeComboBox->currentText()));
	_underlyingComboBox->addItems(underlyings);
	_underlyingComboBox->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
	_underlyingComboBox->setEditable(false);
	connect(_underlyingComboBox.get(), &QComboBox::currentTextChanged, this, &VolatilityManagerPlus::onUnderlyingChange);
	
	_horizontalLayout->addWidget(_parameterDisplayPushButton);
	_horizontalLayout->addWidget(_exchangeLabel.get());
	_horizontalLayout->addWidget(_exchangeComboBox.get());
	_horizontalLayout->addWidget(_underlyingLabel.get());
	_horizontalLayout->addWidget(_underlyingComboBox.get()); 
	_horizontalLayout->addWidget(_actionButton);
	_horizontalLayout->addStretch(1);
	_horizontalLayout->addWidget(_globalEditPushButton);
	_horizontalLayout->addWidget(_globalSavePushButton);
	_horizontalLayout->addWidget(_globalDiscardPushButton);
	_horizontalLayout->addStretch(2);  
	_horizontalLayout->addWidget(_rescaleAllPushButton);

	_verticalLayout->addLayout(_horizontalLayout.get());
	setLayout(_verticalLayout.get());

	auto currentExchangeText = _exchangeComboBox->itemText(0);
	_exchangeComboBox->setCurrentIndex(0);
	emit _exchangeComboBox->currentTextChanged(currentExchangeText);

	auto currentUnderlyingText = _underlyingComboBox->itemText(0);
	emit _underlyingComboBox->currentTextChanged(currentUnderlyingText);
}

void VolatilityManagerPlus::closeEvent(QCloseEvent *event)
{
	event->ignore();
	if (_currentSurfaceWidget)
	{
		auto editCurves = _currentSurfaceWidget->getEditingCurveNames();
		if (editCurves.size())
		{
			QString warningStr = "此窗口有正在编辑的曲线, \n请保存或撤销后再关闭, \ncurvenames=";
			for (auto curveName : editCurves)
			{
				warningStr += curveName + ",";
			}
			QMessageBox::warning(0, "vol曲线编辑未处理", warningStr);
			return;
		}
	}

	return QWidget::closeEvent(event);
}

void VolatilityManagerPlus::onResetUnderlyings(QString const& exchangeStr_) {

	ExchangeId exchangeId = ExchangeIdText.key(exchangeStr_);
	auto underlyings = InstrumentDataModel::getInstance().getUnderlyingsForExchange(exchangeId);

	QString currentText = _underlyingComboBox->currentText();
	_underlyingComboBox->clear();
	_underlyingComboBox->addItems(underlyings);
	int index = underlyings.indexOf(currentText);
	if (index != -1)
	{
		_underlyingComboBox->setCurrentIndex(index);
	}
}
void VolatilityManagerPlus::onUnderlyingChange(QString const& currentUnderlying_)
{
	bool isOnlyContinuous = _onlyContinuousAction->isChecked();
	if (_currentSurfaceWidget)
	{
		auto editCurves = _currentSurfaceWidget->getEditingCurveNames();
		if (editCurves.size())
		{
			auto lastUnderlying = _currentSurfaceWidget->getUnderlying(); 
			if (lastUnderlying != currentUnderlying_
				|| isOnlyContinuous != _currentSurfaceWidget->getOnlyContinuous())
			{
				disconnect(_underlyingComboBox.get(), &QComboBox::currentTextChanged
					, this, &VolatilityManagerPlus::onUnderlyingChange);
				disconnect(_onlyContinuousAction, &QAction::triggered
					, this, &VolatilityManagerPlus::onOnlyContinuous);

				_exchangeComboBox->setCurrentText(ExchangeIdText[_currentSurfaceWidget->getExchangeId()]);
				_underlyingComboBox->setCurrentText(lastUnderlying);
				_onlyContinuousAction->setChecked(_currentSurfaceWidget->getOnlyContinuous());

				connect(_underlyingComboBox.get(), &QComboBox::currentTextChanged
					, this, &VolatilityManagerPlus::onUnderlyingChange);
				connect(_onlyContinuousAction, &QAction::triggered
					, this, &VolatilityManagerPlus::onOnlyContinuous);

				QString warningStr = "此underlying有正在编辑的曲线, \n请保存或撤销后再切换, \ncurvenames=";
				for (auto curveName : editCurves)
				{
					warningStr += curveName + ",";
				}
				QMessageBox::warning(0, "vol曲线编辑未处理", warningStr);
			}
			return;
		}
	}

	ExchangeId exchangeId = ExchangeIdText.key(_exchangeComboBox->currentText());
	QString underlyingId = _underlyingComboBox->currentText();
	if (underlyingId.isEmpty()) return;
	VolatilitySurfaceWidget* volatilitySurfaceWidget;
	//if (_volatilitySurfaceMap.contains(exchangeId) && _volatilitySurfaceMap[exchangeId].contains(underlyingId))
	//{
	//	volatilitySurfaceWidget = _volatilitySurfaceMap[exchangeId][underlyingId];
	//}
	//else
	//{
		volatilitySurfaceWidget = new VolatilitySurfaceWidget(exchangeId, underlyingId, isOnlyContinuous);
		//_volatilitySurfaceMap[exchangeId][underlyingId] = volatilitySurfaceWidget;
	//}
	if (!_currentSurfaceWidget)
	{
		_verticalLayout->addWidget(volatilitySurfaceWidget);
		_currentSurfaceWidget = volatilitySurfaceWidget;
		connect(_rescaleAllPushButton, &QPushButton::clicked, _currentSurfaceWidget, &VolatilitySurfaceWidget::onRescaleAllClicked);
		connect(_globalEditPushButton, &QPushButton::clicked, _currentSurfaceWidget, &VolatilitySurfaceWidget::onGlobalEditClicked);
		connect(_globalSavePushButton, &QPushButton::clicked, _currentSurfaceWidget, &VolatilitySurfaceWidget::onGlobalSaveClicked);
		connect(_globalDiscardPushButton, &QPushButton::clicked, _currentSurfaceWidget, &VolatilitySurfaceWidget::onGlobalDiscardClicked);
		connect(_showBackupCurveAction, &QAction::triggered, _currentSurfaceWidget, &VolatilitySurfaceWidget::showBackupCurveToggled);
	}
	else
	{
		auto replacedWidget = _verticalLayout->replaceWidget(_currentSurfaceWidget, volatilitySurfaceWidget);
		disconnect(_rescaleAllPushButton, &QPushButton::clicked, _currentSurfaceWidget, &VolatilitySurfaceWidget::onRescaleAllClicked);
		disconnect(_globalEditPushButton, &QPushButton::clicked, _currentSurfaceWidget, &VolatilitySurfaceWidget::onGlobalEditClicked);
		disconnect(_globalSavePushButton, &QPushButton::clicked, _currentSurfaceWidget, &VolatilitySurfaceWidget::onGlobalSaveClicked);
		disconnect(_globalDiscardPushButton, &QPushButton::clicked, _currentSurfaceWidget, &VolatilitySurfaceWidget::onGlobalDiscardClicked);
		disconnect(_showBackupCurveAction, &QAction::triggered, _currentSurfaceWidget, &VolatilitySurfaceWidget::showBackupCurveToggled);
	 
		_currentSurfaceWidget->close();
		_currentSurfaceWidget = volatilitySurfaceWidget;
		connect(_rescaleAllPushButton, &QPushButton::clicked, _currentSurfaceWidget, &VolatilitySurfaceWidget::onRescaleAllClicked);
		connect(_globalEditPushButton, &QPushButton::clicked, _currentSurfaceWidget, &VolatilitySurfaceWidget::onGlobalEditClicked);
		connect(_globalSavePushButton, &QPushButton::clicked, _currentSurfaceWidget, &VolatilitySurfaceWidget::onGlobalSaveClicked);
		connect(_globalDiscardPushButton, &QPushButton::clicked, _currentSurfaceWidget, &VolatilitySurfaceWidget::onGlobalDiscardClicked);
		connect(_showBackupCurveAction, &QAction::triggered, _currentSurfaceWidget, &VolatilitySurfaceWidget::showBackupCurveToggled);

		// 解决1、界面切换快了界面出现混乱现象；2、每次切都有内存泄露 [7/4/2020 liujl5]
		replacedWidget->widget()->deleteLater();
		delete replacedWidget;
	}

	// 切换波动率曲线后tab应根据toolbutton同步显示/隐藏 [6/8/2020 liujl5]
	if (_currentSurfaceWidget)
	{		
		if (_parameterDisplayPushButton->isChecked())
		{
			_currentSurfaceWidget->showTab();
		}
		else
		{
			_currentSurfaceWidget->hideTab();
		}
	}
}

void VolatilityManagerPlus::onParameterDisplay(bool isChecked_)
{
	if (isChecked_)
	{
		_currentSurfaceWidget->showTab();
		_globalEditPushButton->hide();
		_globalSavePushButton->hide();
		_globalDiscardPushButton->hide();
	}
	else
	{
		_currentSurfaceWidget->hideTab();
		_globalEditPushButton->show();
		_globalSavePushButton->show();
		_globalDiscardPushButton->show();
	}
}

void VolatilityManagerPlus::onOnlyContinuous(bool checked) {
	 if (_currentSurfaceWidget)
	 {
		 if (_currentSurfaceWidget->getOnlyContinuous() == checked) {
			 return;
		 } 
		  
		 onUnderlyingChange(_underlyingComboBox->currentText());  
	 } 
}
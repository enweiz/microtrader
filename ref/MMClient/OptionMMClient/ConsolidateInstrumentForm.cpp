#include "ConsolidateInstrumentForm.h"
#include "DataTypes.h"
#include "InstrumentDataModel.h"
#include "InstrumentListModel.h"
#include <memory>
#include <QDoubleValidator>
#include <QMessageBox>

ConsolidateInstrumentForm::ConsolidateInstrumentForm(QWidget *parent)
	: QDialog(parent)
{
	ui.setupUi(this);
	initialize();
	connect(ui.clearPushButton, &QPushButton::clicked, ui.exchangeLineEdit, &QLineEdit::clear);
	connect(ui.clearPushButton, &QPushButton::clicked, ui.underlyingLineEdit, &QLineEdit::clear);
	connect(ui.clearPushButton, &QPushButton::clicked, ui.expiryDateDateEdit, &QDateEdit::clear);
	connect(ui.clearPushButton, &QPushButton::clicked, ui.tickLineEdit, &QLineEdit::clear);
}


ConsolidateInstrumentForm::ConsolidateInstrumentForm(std::shared_ptr<InstrumentData> pInstrument_, QWidget *parent)
{
	ui.setupUi(this);
	initialize();
	_model->exchangeId = pInstrument_->exchangeId;
	_model->underlyingId = pInstrument_->underlyingId;
	_model->expiryDate = pInstrument_->expiryDate;
	_model->minTick = pInstrument_->mintick;
	_model->setData(pInstrument_->childInstrumentIds);
	ui.instrumentIdLineEdit->setText(pInstrument_->instrumentId);
	ui.instrumentIdLineEdit->setReadOnly(true);
	ui.consolidatorTypeComboBox->setEnabled(false);
	_pInstrument = pInstrument_;
}

ConsolidateInstrumentForm::~ConsolidateInstrumentForm()
{
}

void ConsolidateInstrumentForm::initialize()
{
	ui.consolidatorTypeComboBox->addItems(CONSOLIDATOR_TYPE_TEXT.values());
	ui.consolidatorTypeComboBox->removeItem(0);
	
	_model = new InstrumentListModel(this);
	ui.listView->setModel(_model);
	ui.listView->setAcceptDrops(true);
	ui.listView->setDropIndicatorShown(true);
	ui.listView->setDragDropMode(QAbstractItemView::DropOnly);
	ui.listView->setDragDropOverwriteMode(false);
	auto updateInstrumentInfo = [this]()
	{
		ui.exchangeLineEdit->setText(ExchangeIdText.value(_model->exchangeId));
		ui.underlyingLineEdit->setText(_model->underlyingId);
		ui.expiryDateDateEdit->setDate(_model->expiryDate);
		ui.tickLineEdit->setText(QString::number(_model->minTick));
	};
	connect(_model, &InstrumentListModel::rowsInserted, updateInstrumentInfo);
	connect(_model, &InstrumentListModel::modelReset, updateInstrumentInfo);
	connect(ui.clearPushButton, &QPushButton::clicked, _model, &InstrumentListModel::onClearInstruments);

	QDoubleValidator* validator = new QDoubleValidator(ui.tickLineEdit);
	ui.tickLineEdit->setValidator(validator);

	connect(ui.buttonBox, &QDialogButtonBox::accepted, this, &ConsolidateInstrumentForm::accept);
	connect(ui.buttonBox, &QDialogButtonBox::rejected, this, &ConsolidateInstrumentForm::reject);
	connect(this, &ConsolidateInstrumentForm::accepted, this, &ConsolidateInstrumentForm::onDialogAccept);
}

void ConsolidateInstrumentForm::onDialogAccept()
{
	auto& childInstrumentIds = dynamic_cast<InstrumentListModel*>(ui.listView->model())->getData();
	QMap<int, QPair<std::shared_ptr<InstrumentData>, std::shared_ptr<InstrumentData>>> putcallPairCheckMap;
	auto& instruments = InstrumentDataModel::getInstance();
	for (auto& childId : childInstrumentIds)
	{
		auto pInstrument = instruments.getInstrumentById(childId);
		if (pInstrument)
		{
			if (pInstrument->kind == CallPut::PUT)
			{
				putcallPairCheckMap[pInstrument->strike].first = pInstrument;
			}
			else if (pInstrument->kind == CallPut::CALL)
			{
				putcallPairCheckMap[pInstrument->strike].second = pInstrument;
			}
		}
	}
	bool errorFlag = false;
	QString errorMessage = "";
	for (auto& putcallPair : putcallPairCheckMap)
	{
		if (putcallPair.first == nullptr || putcallPair.second == nullptr)
		{
			errorFlag = true;
			if (putcallPair.first)
			{
				errorMessage += putcallPair.first->instrumentId + ";";
			}
			else
			{
				errorMessage += putcallPair.second->instrumentId + ";";
			}
		}
	}
	if (errorFlag)
	{
		QMessageBox messageBox;
		messageBox.setWindowTitle("Consolidator Set Confirm");
		messageBox.setText("检查发现Consolidator合约设置可能有误, 存在：" + errorMessage + "可能没有配对合约, 如果强行应用可能会导致服务端清空Consolidator应用合约, 是否继续发送?");
		messageBox.setStandardButtons(QMessageBox::Yes | QMessageBox::No);
		messageBox.setDefaultButton(QMessageBox::No);
		if (messageBox.exec() == QMessageBox::No)
		{
			return;
		}
	}

	std::shared_ptr<InstrumentData> pInstrument;
	if (_pInstrument)
	{
		pInstrument = std::make_shared<InstrumentData>(*_pInstrument);
		pInstrument->childInstrumentIds = childInstrumentIds;
		pInstrument->mintick = ui.tickLineEdit->text().toDouble();
		InstrumentDataModel::getInstance().updateInstrument(pInstrument);
	}
	else
	{
		pInstrument = std::make_shared<InstrumentData>();
		pInstrument->instrumentId = ui.instrumentIdLineEdit->text();
		pInstrument->exchangeId = ExchangeIdText.key(ui.exchangeLineEdit->text());
		pInstrument->underlyingId = ui.underlyingLineEdit->text();
		pInstrument->expiryDate = ui.expiryDateDateEdit->date();
		pInstrument->instrumentType = InstrumentType::Consolidate;
		pInstrument->consolidatorType = CONSOLIDATOR_TYPE_TEXT.key(ui.consolidatorTypeComboBox->currentText());
		pInstrument->childInstrumentIds = childInstrumentIds;
		pInstrument->mintick = ui.tickLineEdit->text().toDouble();
		InstrumentDataModel::getInstance().addInstrument(pInstrument);
	}
}
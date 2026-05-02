#include "BatchExecWindow.h"
#include "ExecDataModel.h"

#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QHeaderView>
#include <QValidator>

using namespace std;

BatchExecData::BatchExecData(QObject *parent) : QObject(parent)
{
}

void BatchExecData::onButtonClicked(int num)
{
	execCondition = static_cast<ExecCondition>(num);
	emit conditionChanged(id);
}

const QMap<BatchExecColumnHeader, QString> BatchExecModel::columnHeaderText
{
	{ BatchExecColumnHeader::INSTRUMENT_ID, "Instrument ID" },
	{ BatchExecColumnHeader::LONG_POS, "多头寸" },
	{ BatchExecColumnHeader::VOLUME, "执行量" },
	{ BatchExecColumnHeader::EXEC, "行权" },
	{ BatchExecColumnHeader::ABANDON, "弃权" },
	{ BatchExecColumnHeader::NO_EXEC, "无操作" },
};

BatchExecModel::BatchExecModel(QObject *parent) : QStandardItemModel(parent)
{
	QStringList columnTitles;
	for (int i = 0; i < static_cast<int>(BatchExecColumnHeader::Count); ++i)
	{
		columnTitles += columnHeaderText[static_cast<BatchExecColumnHeader>(i)];
	}
	setHorizontalHeaderLabels(columnTitles);
}

QVariant BatchExecModel::data(const QModelIndex &index, int role) const
{
	if (!index.isValid())
	{
		return QVariant();
	}
	auto rowData = batchDatas[index.row()];
	auto column = static_cast<BatchExecColumnHeader>(index.column());
	if (role == Qt::DisplayRole)
	{
		switch (column)
		{
		case BatchExecColumnHeader::INSTRUMENT_ID:
			return rowData->pIns->instrumentId;
		case BatchExecColumnHeader::LONG_POS:
			return rowData->pIns->longPosition;
		case BatchExecColumnHeader::VOLUME:
			return rowData->volume;
		default:
			break;
		}
	}
	else if (role == Qt::BackgroundRole)
	{
		QColor execColor = QColor(Qt::green);
		execColor.setAlpha(64);
		QColor abandonColor = QColor(Qt::red);
		abandonColor.setAlpha(64);
		switch (rowData->execCondition)
		{
		case BatchExecData::ExecCondition::EXEC:
			return execColor;
		case BatchExecData::ExecCondition::ABANDON:
			return abandonColor;
		default:
			break;
		}
	}
	else if (role == Qt::TextAlignmentRole)
	{
		switch (column)
		{
		case BatchExecColumnHeader::EXEC:
		case BatchExecColumnHeader::ABANDON:
		case BatchExecColumnHeader::NO_EXEC:
			return Qt::AlignCenter;
		default:
			return Qt::AlignRight;
		}
	}

	return QVariant();
}

bool BatchExecModel::setData(const QModelIndex &index, const QVariant &value, int role)
{
	if (!index.isValid())
		return false;
	if (index.data() == value && role == Qt::EditRole)
		return false;
	auto column = static_cast<BatchExecColumnHeader>(index.column());
	if (column == BatchExecColumnHeader::VOLUME)
	{
		bool convertSuccess;
		auto intValue = value.toInt(&convertSuccess);
		if (!convertSuccess) return false;
		batchDatas[index.row()]->volume = intValue;
		emit dataChanged(index, index);
	}
	return true;
}

Qt::ItemFlags BatchExecModel::flags(const QModelIndex &index) const
{
	auto column = static_cast<BatchExecColumnHeader>(index.column());
	switch (column)
	{
	case BatchExecColumnHeader::VOLUME:
		return QStandardItemModel::flags(index) | Qt::ItemIsEditable;
	case BatchExecColumnHeader::EXEC:
	case BatchExecColumnHeader::ABANDON:
	case BatchExecColumnHeader::NO_EXEC:
		return QStandardItemModel::flags(index) ^ Qt::ItemIsEditable ^ Qt::ItemIsSelectable;
	default:
		return QStandardItemModel::flags(index) ^ Qt::ItemIsEditable;
	}
}

void BatchExecModel::onConditionChanged(int id_)
{
	emit dataChanged(index(id_, 0), index(id_, static_cast<int>(BatchExecColumnHeader::Count) - 1), { Qt::BackgroundColorRole });
}

BatchExecWindow::BatchExecWindow(QWidget *parent) : QDialog(parent)
{
	//exchange
	auto exchanges = InstrumentDataModel::getInstance().getExchanges();
	_exchangeFilterComboBox = new QComboBox(this);
	_exchangeFilterComboBox->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
	_exchangeFilterComboBox->setEditable(false);
	for (auto exchange : exchanges)
	{
		_exchangeFilterComboBox->addItem(ExchangeIdText[exchange]);
	}

	//underlying
	_underlyingFilterComboBox = new QComboBox(this);
	_underlyingFilterComboBox->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
	_underlyingFilterComboBox->setEditable(false);
	auto exchangeId = ExchangeIdText.key(_exchangeFilterComboBox->currentText());
	auto underlyings = InstrumentDataModel::getInstance().getUnderlyingsForExchange(exchangeId);
	_underlyingFilterComboBox->addItems(underlyings);

	//expiry
	_expiryDateFilterComboBox = new QComboBox(this);
	_expiryDateFilterComboBox->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
	_expiryDateFilterComboBox->setEditable(false);
	auto underlying = _underlyingFilterComboBox->currentText();
	auto expiries = InstrumentDataModel::getInstance().getExpiryDateForUnderlying(exchangeId, underlying);
	for (auto expiry : expiries)
	{
		_expiryDateFilterComboBox->addItem(expiry.toString("yyyy-MM-dd"));
	}

	//send
	_sendPushButton = new QPushButton("Send", this);
	_sendPushButton->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
	connect(_sendPushButton, &QPushButton::clicked, this, &BatchExecWindow::onSendPushButtonClicked);

	//table
	_batchTable = new QTableView();
	auto tableModel = new BatchExecModel(this);
	_batchTable->setModel(tableModel);
	_batchTable->verticalHeader()->setDefaultSectionSize(20);
	_batchTable->resizeColumnsToContents();
	resetTable();

	//toplayout
	auto topLayout = new QHBoxLayout();
	topLayout->addWidget(_exchangeFilterComboBox, 0, Qt::AlignLeft);
	topLayout->addWidget(_underlyingFilterComboBox, 0, Qt::AlignLeft);
	topLayout->addWidget(_expiryDateFilterComboBox, 0, Qt::AlignLeft);
	topLayout->addStretch();
	topLayout->addWidget(_sendPushButton, 0, Qt::AlignRight);

	//mainlayout
	auto mainLayout = new QVBoxLayout();
	mainLayout->addLayout(topLayout, 0);
	mainLayout->addWidget(_batchTable, 1);
	setLayout(mainLayout);
	resize(350, 800);
	setWindowTitle("Batch Exec Window");

	connect(_expiryDateFilterComboBox, &QComboBox::currentTextChanged, this, &BatchExecWindow::onExpiryDateFilterCurrentChange);
	connect(_underlyingFilterComboBox, &QComboBox::currentTextChanged, this, &BatchExecWindow::onUnderlyingFilterCurrentChange);
	connect(_exchangeFilterComboBox, &QComboBox::currentTextChanged, this, &BatchExecWindow::onExchangeFilterCurrentChange);
}

void BatchExecWindow::resetTable()
{
	auto exchangeId = ExchangeIdText.key(_exchangeFilterComboBox->currentText());
	auto underlying = _underlyingFilterComboBox->currentText();
	auto expiryDate = QDate::fromString(_expiryDateFilterComboBox->currentText(), "yyyy-MM-dd");
	auto insPairs = InstrumentDataModel::getInstance().getInstrumentForExpiry(exchangeId, underlying, expiryDate);
	auto tableModel = static_cast<BatchExecModel*>(_batchTable->model());
	tableModel->removeRows(0, tableModel->rowCount());
	auto& batchDatas = tableModel->batchDatas;
	if (!batchDatas.empty())
	{
		for (auto pBatchData : batchDatas)
		{
			delete pBatchData;
		}
	}
	batchDatas.clear();
	
	QVector<shared_ptr<InstrumentData>> callIns, putIns;
	for (auto insPair : insPairs)
	{
		if (insPair.first->kind == CallPut::CALL)
		{
			callIns += insPair.first;
		}
		else if (insPair.first->kind == CallPut::PUT)
		{
			putIns += insPair.first;
		}
		if (insPair.second->kind == CallPut::CALL)
		{
			callIns += insPair.second;
		}
		else if (insPair.second->kind == CallPut::PUT)
		{
			putIns += insPair.second;
		}
	}
	auto strikeCmp = [](shared_ptr<InstrumentData> first, shared_ptr<InstrumentData> second)
	{
		return first->strike < second->strike;
	};
	qSort(callIns.begin(), callIns.end(), strikeCmp);
	qSort(putIns.begin(), putIns.end(), strikeCmp);
	QVector<shared_ptr<InstrumentData>> totalIns;
	totalIns += callIns;
	totalIns += putIns;
	auto validator = new QIntValidator(this);
	int i = 0;
	for (auto ins : totalIns)
	{
		batchDatas.push_back(new BatchExecData(this));
		auto batchData = batchDatas.last();
		batchData->id = i;
		batchData->pIns = ins;
		batchData->volume = ins->longPosition;

		tableModel->setItem(i, static_cast<int>(BatchExecColumnHeader::INSTRUMENT_ID), new QStandardItem(ins->instrumentId));

		batchData->execConditionRadioButtonGroup = new QButtonGroup(this);
		batchData->execConditionRadioButtonGroup->setExclusive(true);
		auto execRadioButton = new QRadioButton(this);
		auto abandonRadioButton = new QRadioButton(this);
		auto noexecRadioButton = new QRadioButton(this);
		batchData->execConditionRadioButtonGroup->addButton(execRadioButton, static_cast<int>(BatchExecData::ExecCondition::EXEC));
		batchData->execConditionRadioButtonGroup->addButton(abandonRadioButton, static_cast<int>(BatchExecData::ExecCondition::ABANDON));
		batchData->execConditionRadioButtonGroup->addButton(noexecRadioButton, static_cast<int>(BatchExecData::ExecCondition::NO_ACTION));
		noexecRadioButton->setChecked(true);

		void (QButtonGroup::*fun)(int) = &QButtonGroup::buttonClicked;
		connect(batchData->execConditionRadioButtonGroup, fun, batchData, &BatchExecData::onButtonClicked);
		connect(batchData, &BatchExecData::conditionChanged, tableModel, &BatchExecModel::onConditionChanged);

		auto execWidget = new QWidget(_batchTable);
		auto execLayout = new QHBoxLayout(execWidget);
		execLayout->addWidget(execRadioButton, 0, Qt::AlignCenter);
		execLayout->setMargin(0);

		auto abandonWidget = new QWidget(_batchTable);
		auto abandonLayout = new QHBoxLayout(abandonWidget);
		abandonLayout->addWidget(abandonRadioButton, 0, Qt::AlignCenter);
		abandonLayout->setMargin(0);

		auto noexecWidget = new QWidget(_batchTable);
		auto noexecLayout = new QHBoxLayout(noexecWidget);
		noexecLayout->addWidget(noexecRadioButton, 0, Qt::AlignCenter);
		noexecLayout->setMargin(0);

		_batchTable->setIndexWidget(tableModel->index(i, static_cast<int>(BatchExecColumnHeader::EXEC)), execWidget);
		_batchTable->setIndexWidget(tableModel->index(i, static_cast<int>(BatchExecColumnHeader::ABANDON)), abandonWidget);
		_batchTable->setIndexWidget(tableModel->index(i, static_cast<int>(BatchExecColumnHeader::NO_EXEC)), noexecWidget);

		++i;
	}
}

void BatchExecWindow::onExchangeFilterCurrentChange(const QString &currentText_)
{
	auto exchangeId = ExchangeIdText.key(currentText_);
	auto underlyings = InstrumentDataModel::getInstance().getUnderlyingsForExchange(exchangeId);
	_underlyingFilterComboBox->clear();
	_underlyingFilterComboBox->addItems(underlyings);
	
	onUnderlyingFilterCurrentChange(_underlyingFilterComboBox->currentText());
}

void BatchExecWindow::onUnderlyingFilterCurrentChange(const QString &currentText_)
{
	auto exchangeId = ExchangeIdText.key(_exchangeFilterComboBox->currentText());
	auto underlying = _underlyingFilterComboBox->currentText();
	auto expiries = InstrumentDataModel::getInstance().getExpiryDateForUnderlying(exchangeId, underlying);
	_expiryDateFilterComboBox->clear();
	for (auto expiry : expiries)
	{
		_expiryDateFilterComboBox->addItem(expiry.toString("yyyy-MM-dd"));
	}

	onExpiryDateFilterCurrentChange(_expiryDateFilterComboBox->currentText());
}

void BatchExecWindow::onExpiryDateFilterCurrentChange(const QString &currentText_)
{
	resetTable();
}

void BatchExecWindow::onSendPushButtonClicked(bool clicked_)
{
	auto tableModel = static_cast<BatchExecModel*>(_batchTable->model());
	auto& batchDatas = tableModel->batchDatas;
	for (auto& batchData : batchDatas)
	{
		auto volume = batchData->volume;
		if (batchData->execCondition == BatchExecData::ExecCondition::EXEC && volume)
		{
			ExecData exec;
			exec.instrumentId = batchData->pIns->instrumentId;
			exec.exchangeId = batchData->pIns->exchangeId;
			exec.platformId = batchData->pIns->platformId;
			exec.volume = volume;
			exec.execType = ExecType::EXEC;
			exec.openClose = OpenClose::CLOSE;
			ExecDataModel::getInstance().sendExec(exec);
		}
		else if (batchData->execCondition == BatchExecData::ExecCondition::ABANDON && volume)
		{
			ExecData exec;
			exec.instrumentId = batchData->pIns->instrumentId;
			exec.exchangeId = batchData->pIns->exchangeId;
			exec.platformId = batchData->pIns->platformId;
			exec.volume = volume;
			exec.execType = ExecType::ABANDON;
			exec.openClose = OpenClose::CLOSE;
			ExecDataModel::getInstance().sendExec(exec);
		}
	}
}
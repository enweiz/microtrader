#include <QComboBox>
#include <QSet>
#include <QCompleter>
#include <QMessageBox>

#include "UpdatePositionDialog.h"
#include "PortfolioDataModel.h"
#include "InstrumentDataModel.h"
#include "RiskSourceModel.h"

UpdatePositionModel::UpdatePositionModel(QWidget *parent) : QAbstractTableModel(parent)
{
}

int UpdatePositionModel::rowCount(const QModelIndex &parent) const
{
	return _data.size();
}

int UpdatePositionModel::columnCount(const QModelIndex& parent) const
{
	return static_cast<int>(UpdatePositionTableColumnHeader::END_OF_COLUMN);
}

QVariant UpdatePositionModel::headerData(int section, Qt::Orientation orientation, int role) const
{
	if (role == Qt::DisplayRole || role == Qt::EditRole)
	{
		if (orientation == Qt::Horizontal)
		{
			auto col = UpdatePositionTableColumnHeader(section);
			return headerText[col];
		}
		else if (orientation == Qt::Vertical)
		{
			return section + 1;
		}
	}
	return QVariant();
}

QVariant UpdatePositionModel::data(const QModelIndex &index, int role) const
{
	if (!index.isValid())
	{
		return QVariant();
	}
	if (role == Qt::DisplayRole || role == Qt::EditRole)
	{
		auto& data = _data[index.row()];
		switch (static_cast<UpdatePositionTableColumnHeader>(index.column()))
		{
		case UpdatePositionTableColumnHeader::INSTRUMENT_ID:
			return data.instrumentId;
		case UpdatePositionTableColumnHeader::EXCHANGE_ID:
			return ExchangeIdText[data.exchangeId];
		case UpdatePositionTableColumnHeader::DATE_TIME:
			return data.datetime;
		case UpdatePositionTableColumnHeader::PORTFOLIO_ID:
			return PortfolioDataModel::getInstance().getPortfolioById(data.portfolioId)->portfolioName;
		case UpdatePositionTableColumnHeader::STRATEGY_ID:
			return data.strategyId;
		case UpdatePositionTableColumnHeader::PLATFORM_ID:
			return PlatformIdText[data.platformId];
		case UpdatePositionTableColumnHeader::LONGSHORT:
			return LongShortText[data.longshort];
		case UpdatePositionTableColumnHeader::PRICE:
			return data.price;
		case UpdatePositionTableColumnHeader::VOLUME:
			return data.volume;
		case UpdatePositionTableColumnHeader::OPEN_CLOSE:
			return OpenCloseText[data.openclose];
		default:
			break;
		}
	}
	else if (role == Qt::TextColorRole)
	{
		auto& data = _data[index.row()];
		switch (static_cast<UpdatePositionTableColumnHeader>(index.column()))
		{
		case UpdatePositionTableColumnHeader::VOLUME:
			if (data.volume <= 0)
			{
				return QColor(Qt::red);
			}
			break;
		case UpdatePositionTableColumnHeader::LONGSHORT:
			if (data.longshort == LongShort::UNINITIALIZED)
			{
				return QColor(Qt::red);
			}
			break;
		case UpdatePositionTableColumnHeader::PRICE:
			if (data.price < 0)
			{
				return QColor(Qt::red);
			}
		default:
			break;
		}
	}
	return QVariant();
}

bool UpdatePositionModel::setData(const QModelIndex &index, const QVariant &value, int role)
{
	if (role == Qt::EditRole)
	{
		auto column = static_cast<UpdatePositionTableColumnHeader>(index.column());
		auto &updateData = _data[index.row()];
		beginResetModel();
		switch (column)
		{
		case UpdatePositionTableColumnHeader::INSTRUMENT_ID:
		{
			auto instrumentId = value.toString();
			auto pIns = InstrumentDataModel::getInstance().getInstrumentById(instrumentId);
			if (pIns)
			{
				updateData.instrumentId = instrumentId;
				updateData.exchangeId = pIns->exchangeId;
				updateData.platformId = pIns->platformId;
			}
		}
			break;
		case UpdatePositionTableColumnHeader::EXCHANGE_ID:
			updateData.exchangeId = static_cast<ExchangeId>(value.toInt());
			break;
		case UpdatePositionTableColumnHeader::DATE_TIME:
			updateData.datetime = value.toDateTime();
			break;
		case UpdatePositionTableColumnHeader::PORTFOLIO_ID:
			updateData.portfolioId = value.toInt();
			break;
		case UpdatePositionTableColumnHeader::STRATEGY_ID:
			updateData.strategyId = value.toInt();
			break;
		case UpdatePositionTableColumnHeader::PLATFORM_ID:
			updateData.platformId = static_cast<PlatformId>(value.toInt());
			break;
		case UpdatePositionTableColumnHeader::LONGSHORT:
			updateData.longshort = static_cast<LongShort>(value.toInt());
			break;
		case UpdatePositionTableColumnHeader::PRICE:
			updateData.price = value.toDouble();
			break;
		case UpdatePositionTableColumnHeader::VOLUME:
			updateData.volume = value.toInt();
			break;
		case UpdatePositionTableColumnHeader::OPEN_CLOSE:
			updateData.openclose = OpenCloseText.key(value.toString());
			break;
		default:
			break;
		}
		endResetModel();
		return true;
	}
	return false;
}

Qt::ItemFlags UpdatePositionModel::flags(const QModelIndex &index) const
{
	return QAbstractTableModel::flags(index) | Qt::ItemFlag::ItemIsEditable;
}

void UpdatePositionModel::addUpdatePosition(QString instrumentId_, int updatePosition_, double price_)
{
	if (!updatePosition_) return;
	beginResetModel();
	UpdatePositionData newData;

	auto pInstrument = InstrumentDataModel::getInstance().getInstrumentById(instrumentId_);
	if (pInstrument)
	{
		newData.exchangeId = pInstrument->exchangeId;
		newData.platformId = pInstrument->platformId;
	}

	newData.datetime = QDateTime::currentDateTime();
	newData.instrumentId = instrumentId_;
	newData.volume = abs(updatePosition_);
	if (updatePosition_ > 0)
	{
		newData.longshort = LongShort::LONG;
	}
	else if(updatePosition_ < 0)
	{
		newData.longshort = LongShort::SHORT;
	}
	newData.price = price_;
	_data.push_back(newData);
	endResetModel();
}

void UpdatePositionModel::insertNewData()
{
	beginResetModel();
	UpdatePositionData newData;
	newData.datetime = QDateTime::currentDateTime();
	_data.push_back(newData);
	endResetModel();
}

void UpdatePositionModel::deleteData(int rowIndex)
{
	beginResetModel();
	_data.remove(rowIndex, 1);
	endResetModel();
}

QString UpdatePositionModel::getData()
{
	QString ret;
	QTextStream ss(&ret);
	QString error;
	QTextStream errSS(&error);
	for (auto& data : _data)
	{
		auto pInstrument = InstrumentDataModel::getInstance().getInstrumentById(data.instrumentId);
		if (!pInstrument || data.longshort == LongShort::UNINITIALIZED || data.volume <= 0 || data.price < 0)
		{
			errSS << data.instrumentId
				<< "|" << static_cast<int>(data.exchangeId)
				<< "|" << data.datetime.toString("yyyyMMddhhmmss")
				<< "|" << data.portfolioId
				<< "|" << data.strategyId
				<< "|" << static_cast<int>(data.platformId)
				<< "|" << static_cast<int>(data.longshort)
				<< "|" << static_cast<int>(data.price*pInstrument->minTickMultiplier + 0.5)
				<< "|" << data.volume
				<< "|" << static_cast<int>(data.openclose)
				<< "\n";
		}
		else
		{
			ss << data.instrumentId
				<< "|" << static_cast<int>(data.exchangeId)
				<< "|" << data.datetime.toString("yyyyMMddhhmmss")
				<< "|" << data.portfolioId
				<< "|" << data.strategyId
				<< "|" << static_cast<int>(data.platformId)
				<< "|" << static_cast<int>(data.longshort)
				<< "|" << static_cast<int>(data.price*pInstrument->minTickMultiplier + 0.5)
				<< "|" << data.volume
				<< "|" << static_cast<int>(data.openclose)
				<< ";";
		}
	}
	if (error.size())
	{
		QMessageBox messageBox;
		messageBox.setWindowTitle("错误的补持仓数据");
		messageBox.setText("有多于一条数据有错误, 请修正后再提交:\n" + error);
		messageBox.setStandardButtons(QMessageBox::Yes);
		messageBox.exec();
		return QString();
	}
	else
	{
		return ret;
	}
}

QWidget* UpdatePositionDelegate::createEditor(QWidget *parent, const QStyleOptionViewItem &option, const QModelIndex &index) const
{
	auto column = static_cast<UpdatePositionTableColumnHeader>(index.column());
	switch (column)
	{
	case UpdatePositionTableColumnHeader::INSTRUMENT_ID:
	{
		auto editor = new QComboBox(parent);
		editor->setEditable(true);
		editor->setDuplicatesEnabled(false);
		auto const& instruments = InstrumentDataModel::getInstance().data();
		if (instruments.size())
		{
			QList<QString> instrumentIdList;
			for (auto pInstrument : instruments)
			{
				editor->addItem(pInstrument->instrumentId);
				instrumentIdList += pInstrument->instrumentId;
			}
			auto completer = new QCompleter(instrumentIdList, editor);
			editor->setCompleter(completer);
		}
		return editor;
	}
	case UpdatePositionTableColumnHeader::EXCHANGE_ID:
	{
		auto editor = new QComboBox(parent);
		editor->setEditable(false);
		for (auto key : ExchangeIdText.keys())
		{
			if (key > ExchangeId::UNKNOWN_EXCHANGE)
			{
				editor->addItem(ExchangeIdText.value(key, ""));
			}
		}
		return editor;
	}
	case UpdatePositionTableColumnHeader::PORTFOLIO_ID:
	{
		auto editor = new QComboBox(parent);
		editor->setEditable(false);
		for (auto portfolio : PortfolioDataModel::getInstance().data())
		{
			editor->addItem(portfolio.portfolioName);
		}
		return editor;
	}
	case UpdatePositionTableColumnHeader::PLATFORM_ID:
	{
		auto editor = new QComboBox(parent);
		editor->setEditable(false);
		for (auto key : PlatformIdText.keys())
		{
			if (key > PlatformId::UNKNOWN)
			{
				editor->addItem(PlatformIdText.value(key, ""));
			}
		}
		return editor;
	}
	case UpdatePositionTableColumnHeader::LONGSHORT:
	{
		auto editor = new QComboBox(parent);
		editor->setEditable(false);
		for (auto key : LongShortText.keys())
		{
			if (key < LongShort::UNINITIALIZED)
			{
				editor->addItem(LongShortText.value(key, ""));
			}
		}
		return editor;
	}
	case UpdatePositionTableColumnHeader::OPEN_CLOSE:
	{
		auto editor = new QComboBox(parent);
		editor->setEditable(false);
		for (auto key : OpenCloseText.keys())
		{
			if (key < OpenClose::UNINITIALIZED)
			{
				editor->addItem(OpenCloseText.value(key, ""));
			}
		}
		return editor;
	}
	default:
		return QStyledItemDelegate::createEditor(parent, option, index);
	}
}

void UpdatePositionDelegate::setEditorData(QWidget *editor, const QModelIndex &index) const
{
	auto column = static_cast<UpdatePositionTableColumnHeader>(index.column());
	if (column == UpdatePositionTableColumnHeader::EXCHANGE_ID)
	{
		auto comboBox = qobject_cast<QComboBox*>(editor);
		auto ind = comboBox->findText(index.data(Qt::EditRole).toString());
		if (ind >= 0)
			comboBox->setCurrentIndex(ind);
	}
	else if (column == UpdatePositionTableColumnHeader::PLATFORM_ID)
	{
		auto comboBox = qobject_cast<QComboBox*>(editor);
		auto ind = comboBox->findText(index.data(Qt::EditRole).toString());
		if (ind >= 0)
			comboBox->setCurrentIndex(ind);
	}
	else if (column == UpdatePositionTableColumnHeader::LONGSHORT)
	{
		auto comboBox = qobject_cast<QComboBox*>(editor);
		auto ind = comboBox->findText(index.data(Qt::EditRole).toString());
		if (ind >= 0)
			comboBox->setCurrentIndex(ind);
	}
	else if (column == UpdatePositionTableColumnHeader::PORTFOLIO_ID)
	{
		auto comboBox = qobject_cast<QComboBox*>(editor);
		auto ind = comboBox->findText(index.data(Qt::EditRole).toString());
		if (ind >= 0)
			comboBox->setCurrentIndex(ind);
	}
	else
	{
		QStyledItemDelegate::setEditorData(editor, index);
	}
}

void UpdatePositionDelegate::setModelData(QWidget *editor, QAbstractItemModel *model, const QModelIndex &index) const
{
	auto column = static_cast<UpdatePositionTableColumnHeader>(index.column());
	if (column == UpdatePositionTableColumnHeader::EXCHANGE_ID)
	{
		auto comboBox = qobject_cast<QComboBox*>(editor);
		model->setData(index, static_cast<int>(ExchangeIdText.key(comboBox->currentText())));
	}
	else if (column == UpdatePositionTableColumnHeader::PLATFORM_ID)
	{
		auto comboBox = qobject_cast<QComboBox*>(editor);
		model->setData(index, static_cast<int>(PlatformIdText.key(comboBox->currentText())));
	}
	else if (column == UpdatePositionTableColumnHeader::LONGSHORT)
	{
		auto comboBox = qobject_cast<QComboBox*>(editor);
		model->setData(index, static_cast<int>(LongShortText.key(comboBox->currentText())));
	}
	else if (column == UpdatePositionTableColumnHeader::PORTFOLIO_ID)
	{
		auto comboBox = qobject_cast<QComboBox*>(editor);
		model->setData(index, PortfolioDataModel::getInstance().getPortfolioIdByName(comboBox->currentText()));
	}
	else
	{
		QStyledItemDelegate::setModelData(editor, model, index);
	}
}

UpdatePositionDialog::UpdatePositionDialog(QWidget *parent)
	: QDialog(parent)
{
	setupUi(this);
	setLayout(verticalLayout);
	
	editTable->verticalHeader()->setDefaultSectionSize(20);
	_model = new UpdatePositionModel();
	editTable->setModel(_model);
	auto editDelegate = new UpdatePositionDelegate(this);
	editTable->setItemDelegate(editDelegate);
	editTable->resizeColumnsToContents();

	connect(addButton, &QPushButton::clicked, this, &UpdatePositionDialog::onAddButtonClicked);
	connect(deleteButton, &QPushButton::clicked, this, &UpdatePositionDialog::onDeleteButtonClicked);
}

void UpdatePositionDialog::onAddButtonClicked()
{
	_model->insertNewData();
}

void UpdatePositionDialog::onDeleteButtonClicked()
{
	auto selectedIndices = editTable->selectionModel()->selectedIndexes();
	QSet<int> rowIndexes;
	for(auto index: selectedIndices)
	{
		if (!rowIndexes.contains(index.row()))
		{
			rowIndexes.insert(index.row());
		}
	}
	QList<int> rowIndicesList = QList<int>::fromSet(rowIndexes);
	qSort(rowIndicesList.rbegin(), rowIndicesList.rend());
	for (auto rowIndex : rowIndicesList)
	{
		_model->deleteData(rowIndex);
	}
	int lastNum = *rowIndicesList.begin() + 1 - rowIndicesList.size();
	lastNum = lastNum > _model->rowCount() ? _model->rowCount() : lastNum;
	editTable->selectRow(lastNum);
}

void UpdatePositionDialog::accept()
{
	auto data = _model->getData();
	if (data.size())
	{
		RiskSourceModel::getInstance().updatePositions(data);
		QDialog::accept();
	}
}

void UpdatePositionDialog::addUpdatePosition(QString instrumentId_, int updatePosition_, double price_)
{
	static_cast<UpdatePositionModel*>(editTable->model())->addUpdatePosition(instrumentId_, updatePosition_, price_);
}
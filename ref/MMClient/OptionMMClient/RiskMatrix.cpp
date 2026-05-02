#include "RiskMatrix.h"
#include "RiskSourceModel.h"
#include "InstrumentDataModel.h"

#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QPushButton>
#include <QColor>
#include <QMouseEvent>
#include <QSortFilterProxyModel>

using namespace std;

const QMap<RiskMatrixDetailColumnHeader, QString> RiskMatrixDetailModel::headerText
{
	{ RiskMatrixDetailColumnHeader::INSTRUMENT_ID, "InstrumentID" },
	{ RiskMatrixDetailColumnHeader::PNL_CHANGE, "P&L Change" },
};

RiskMatrixDetailModel::RiskMatrixDetailModel(QString underlying_, int SChangePercent_, int volChangePercent_, QObject *parent)
	: QAbstractTableModel(parent)
{
	_underlying = underlying_;
	_SChangePercent = SChangePercent_;
	_volChangePercent = volChangePercent_;
}

int RiskMatrixDetailModel::rowCount(const QModelIndex &parent) const
{
	return _data.size();
}

int RiskMatrixDetailModel::columnCount(const QModelIndex &parent) const
{
	return static_cast<int>(RiskMatrixDetailColumnHeader::Count);
}

QVariant RiskMatrixDetailModel::headerData(int section, Qt::Orientation orientation, int role) const
{
	if (orientation == Qt::Horizontal)
	{
		if (role == Qt::DisplayRole)
			return headerText[static_cast<RiskMatrixDetailColumnHeader>(section)];
	}
	return QVariant();
}

QVariant RiskMatrixDetailModel::data(const QModelIndex &index, int role) const
{
	if (role == Qt::DisplayRole)
	{
		auto column = static_cast<RiskMatrixDetailColumnHeader>(index.column());
		auto& rowData = _data[index.row()];
		switch (column)
		{
		case RiskMatrixDetailColumnHeader::INSTRUMENT_ID:
			return rowData.instrumentId;
		case RiskMatrixDetailColumnHeader::PNL_CHANGE:
			return rowData.pnlChange;
		default:
			break;
		}
	}
	else if (role == Qt::TextColorRole)
	{
		auto column = static_cast<RiskMatrixDetailColumnHeader>(index.column());
		auto& rowData = _data[index.row()];
		switch (column)
		{
		case RiskMatrixDetailColumnHeader::PNL_CHANGE:
			if (rowData.pnlChange > 0)
				return QColor(Qt::red);
			else if (rowData.pnlChange < 0)
				return QColor(Qt::darkGreen);
			break;
		default:
			break;
		}
	}
	else if (role == Qt::TextAlignmentRole)
	{
		auto column = static_cast<RiskMatrixDetailColumnHeader>(index.column());
		switch (column)
		{
		case RiskMatrixDetailColumnHeader::INSTRUMENT_ID:
			return Qt::AlignLeft;
		case RiskMatrixDetailColumnHeader::PNL_CHANGE:
			return Qt::AlignRight;
		default:
			break;
		}
	}
	return QVariant();
}

void RiskMatrixDetailModel::refresh(QString underlying_, int SChangePercent_, int volChangePercent_)
{
	if (underlying_ == _underlying && SChangePercent_ == _SChangePercent && volChangePercent_ == _volChangePercent)
	{
		auto riskMatrixDetail = RiskSourceModel::getInstance().getRiskMatrixDetail(_underlying, _SChangePercent, _volChangePercent);

		beginResetModel();
		_data.clear();
		for (auto id : riskMatrixDetail.keys())
		{
			int pnlInt = riskMatrixDetail[id];
			if (pnlInt)
			{
				RiskMatrixDetailData newDetail;
				newDetail.instrumentId = id;
				newDetail.pnlChange = round(pnlInt*0.01) + 0.5;
				_data.push_back(newDetail);
			}
		}
		endResetModel();
	}
}

RiskMatrixDetailDialog::RiskMatrixDetailDialog(QString underlying_, int SChangePercent_, int volChangePercent_, QWidget *parent)
	: QDialog(parent)
{
	auto mainLayout = new QVBoxLayout();
	_detailTable = new ResizableTableView(this);
	auto detailModel = new RiskMatrixDetailModel(underlying_, SChangePercent_, volChangePercent_, _detailTable);
	QSortFilterProxyModel* proxyModel = new QSortFilterProxyModel(_detailTable);
	proxyModel->setDynamicSortFilter(true);
	proxyModel->setSourceModel(detailModel);
	_detailTable->setModel(proxyModel);
	_detailTable->setSortingEnabled(true);
	_detailTable->verticalHeader()->setDefaultSectionSize(20);

	mainLayout->addWidget(_detailTable);
	setLayout(mainLayout);
	setWindowTitle("Risk Matrix Detail-" + underlying_ + "-S" + QString::number(SChangePercent_) + "%-vol" + QString::number(volChangePercent_) + "%");

	connect(&RiskSourceModel::getInstance(), &RiskSourceModel::riskMatrixDetailRefreshed, detailModel, &RiskMatrixDetailModel::refresh);
}

bool RiskMatrixDelegate::editorEvent(QEvent *event, QAbstractItemModel *model, const QStyleOptionViewItem &option, const QModelIndex &index)
{
	switch (event->type())
	{
	case QEvent::MouseButtonPress:
	{
		auto underlying = reinterpret_cast<RiskMatrix*>(parent())->getUnderlying();
		auto SChange = SChangeList[index.column()];
		auto volChange = volChangeList[index.row()];
		RiskSourceModel::getInstance().queryRiskMatrixDetail(underlying, SChange, volChange);
		auto detailDialog = new RiskMatrixDetailDialog(underlying, SChange, volChange);
		detailDialog->show();
		_detailDialogs.push_back(detailDialog);
	}
	break;
	default:
		break;
	}

	return true;
}

void RiskMatrixDelegate::cleanupWindows()
{
	for (auto detailDialog : _detailDialogs)
	{
		if (detailDialog) detailDialog->close();
	}
}

RiskMatrix::RiskMatrix(QWidget *parent) : QDialog(parent)
{
	auto mainLayout = new QVBoxLayout();

	auto topLayout = new QHBoxLayout();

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

	//refresh
	auto refreshButton = new QPushButton("recalc", this);
	refreshButton->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);

	topLayout->addWidget(_exchangeFilterComboBox, 0, Qt::AlignLeft);
	topLayout->addWidget(_underlyingFilterComboBox, 0, Qt::AlignLeft);
	topLayout->addStretch();
	topLayout->addWidget(refreshButton, 0, Qt::AlignRight);

	//risktable
	_riskTable = new QTableWidget(volChangeList.size(), SChangeList.size(), this);
	_riskTable->verticalHeader()->setDefaultSectionSize(20);

	_delegateModel = new RiskMatrixDelegate(this);
	_riskTable->setItemDelegate(_delegateModel);

	auto STitleList = QStringList();
	for (auto SChange : SChangeList)
	{
		if (SChange < 0)
		{
			STitleList << "S" + QString::number(SChange) + "%";
		}
		else if (SChange > 0)
		{
			STitleList << "S+" + QString::number(SChange) + "%";
		}
		else //SChange==0
		{
			STitleList << "S0";
		}
	}
	_riskTable->setHorizontalHeaderLabels(STitleList);

	auto volList = QStringList();
	for (auto volChange : volChangeList)
	{
		if (volChange < 0)
		{
			volList << "vol" + QString::number(volChange) + "%";
		}
		else if (volChange > 0)
		{
			volList << "vol+" + QString::number(volChange) + "%";
		}
		else //volChange==0
		{
			volList << "vol0";
		}
	}
	_riskTable->setVerticalHeaderLabels(volList);

	for (int i = 0; i < SChangeList.size(); ++i)
	{
		_riskTable->horizontalHeaderItem(i)->setTextAlignment(Qt::AlignCenter);
	}
	for (int i = 0; i < volChangeList.size(); ++i)
	{
		_riskTable->verticalHeaderItem(i)->setTextAlignment(Qt::AlignCenter);
	}

	mainLayout->addLayout(topLayout, 0);
	mainLayout->addWidget(_riskTable, 1);
	setLayout(mainLayout);
	setWindowTitle("Risk Matrix");

	connect(_underlyingFilterComboBox, &QComboBox::currentTextChanged, this, &RiskMatrix::onUnderlyingFilterCurrentChange);
	connect(_exchangeFilterComboBox, &QComboBox::currentTextChanged, this, &RiskMatrix::onExchangeFilterCurrentChange);
	connect(refreshButton, &QPushButton::clicked, this, &RiskMatrix::onRefreshButtonClicked);
	connect(&RiskSourceModel::getInstance(), &RiskSourceModel::riskMatrixRefreshed, this, &RiskMatrix::refresh);

	refresh();
	auto underlying = _underlyingFilterComboBox->currentText();
	auto riskMatrix = RiskSourceModel::getInstance().getRiskMatrix(underlying);
	if (riskMatrix.size() != volChangeList.size() * SChangeList.size())
	{
		RiskSourceModel::getInstance().queryRiskMatrix();
	}
	resize(1000, 600);
}

void RiskMatrix::closeEvent(QCloseEvent *event)
{
	_delegateModel->cleanupWindows();
	return QDialog::closeEvent(event);
}

void RiskMatrix::onRefreshButtonClicked()
{
	RiskSourceModel::getInstance().queryRiskMatrix();
}

void RiskMatrix::onExchangeFilterCurrentChange(const QString &currentText_)
{
	auto exchangeId = ExchangeIdText.key(currentText_);
	auto underlyings = InstrumentDataModel::getInstance().getUnderlyingsForExchange(exchangeId);
	_underlyingFilterComboBox->clear();
	_underlyingFilterComboBox->addItems(underlyings);

	onUnderlyingFilterCurrentChange(_underlyingFilterComboBox->currentText());
}

void RiskMatrix::onUnderlyingFilterCurrentChange(const QString &currentText_)
{
	auto exchangeId = ExchangeIdText.key(_exchangeFilterComboBox->currentText());
	auto underlying = _underlyingFilterComboBox->currentText();
	
	refresh();
}

void RiskMatrix::refresh()
{
	auto underlying = _underlyingFilterComboBox->currentText();
	auto riskMatrix = RiskSourceModel::getInstance().getRiskMatrix(underlying);
	
	if (riskMatrix.size() == volChangeList.size() * SChangeList.size())
	{
		for (int i = 0; i < volChangeList.size(); ++i)
		{
			for (int j = 0; j < SChangeList.size(); ++j)
			{
				int pnlChange = round(riskMatrix[SChangeList.size() * i + j] * 0.01);
				auto item = new QTableWidgetItem(QLocale(QLocale::Chinese).toCurrencyString(pnlChange, " "));
				item->setTextAlignment(Qt::AlignRight);
				if (pnlChange < 0)
				{
					item->setTextColor(QColor(Qt::darkGreen));
				}
				else if(pnlChange > 0)
				{
					item->setTextColor(QColor(Qt::red));
				}
				_riskTable->setItem(i, j, item);
			}
		}
	}
	else
	{
		for (int i = 0; i < volChangeList.size(); ++i)
		{
			for (int j = 0; j < SChangeList.size(); ++j)
			{
				auto item = new QTableWidgetItem("nan");
				item->setTextAlignment(Qt::AlignRight);
				_riskTable->setItem(i, j, item);
			}
		}
	}
	_riskTable->resizeColumnsToContents();
}

QString RiskMatrix::getUnderlying()
{
	return _underlyingFilterComboBox->currentText();
}
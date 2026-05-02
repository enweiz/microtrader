#include "AdjustPortfolioDialog.h"
#include "InstrumentDataModel.h"
#include "RiskSourceModel.h"
#include "PortfolioDataModel.h"

#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QPushButton>
#include <QLabel>
#include <QComboBox>

AdjustPortfolioModel::AdjustPortfolioModel(QStringList instrumentList_, int originPortfolioId_, int targetPortfolioId_, QWidget *parent)
	: _instrumentList(instrumentList_), _originPortfolioId(originPortfolioId_), _targetPortfolioId(targetPortfolioId_)
{
	initialize();
}

void AdjustPortfolioModel::reset(int targetPortfolioId_)
{
	_targetPortfolioId = targetPortfolioId_;
	initialize();
}

void AdjustPortfolioModel::allSetToTarget()
{
	beginResetModel();
	for (auto& data : _data)
	{
		data.targetPortfolioLongPosition = data.totalLongPosition;
		data.targetPortfolioShortPosition = data.totalShortPosition;
		data.originPortfolioLongPosition = 0;
		data.originPortfolioShortPosition = 0;
	}
	endResetModel();
}

void AdjustPortfolioModel::initialize()
{
	beginResetModel();
	_data.clear();
	_initData.clear();
	for (auto instrumentId : _instrumentList)
	{
		auto& originRisk = RiskSourceModel::getInstance().getRiskOfPortfolioByInstrumentId(_originPortfolioId, instrumentId);
		auto& targetRisk = RiskSourceModel::getInstance().getRiskOfPortfolioByInstrumentId(_targetPortfolioId, instrumentId);
		AdjustPortfolioData newData;
		newData.instrumentId = instrumentId;
		if (originRisk.instrumentId == instrumentId)
		{
			newData.originPortfolioLongPosition = originRisk.longPosition;
			newData.originPortfolioShortPosition = originRisk.shortPosition;
		}
		if (targetRisk.instrumentId == instrumentId)
		{
			newData.targetPortfolioLongPosition = targetRisk.longPosition;
			newData.targetPortfolioShortPosition = targetRisk.shortPosition;
		}
		newData.totalLongPosition = newData.originPortfolioLongPosition + newData.targetPortfolioLongPosition;
		newData.totalShortPosition = newData.originPortfolioShortPosition + newData.targetPortfolioShortPosition;
		_data.push_back(newData);
		_initData[newData.instrumentId] = newData;
	}
	endResetModel();
}

int AdjustPortfolioModel::rowCount(const QModelIndex &parent) const
{
	return _data.size();
}

int AdjustPortfolioModel::columnCount(const QModelIndex& parent) const
{
	return static_cast<int>(AdjustPortfolioTableColumnHeader::END_OF_COLUMN);
}

QVariant AdjustPortfolioModel::headerData(int section, Qt::Orientation orientation, int role) const
{
	if (role == Qt::DisplayRole || role == Qt::EditRole)
	{
		if (orientation == Qt::Horizontal)
		{
			return headerText[static_cast<AdjustPortfolioTableColumnHeader>(section)];
		}
	}
	return QVariant();
}

QVariant AdjustPortfolioModel::data(const QModelIndex &index, int role) const
{
	if (!index.isValid())
	{
		return QVariant();
	}
	if (role == Qt::DisplayRole || role == Qt::EditRole)
	{
		auto column = static_cast<AdjustPortfolioTableColumnHeader>(index.column());
		auto& data = _data[index.row()];
		switch (column)
		{
		case AdjustPortfolioTableColumnHeader::INSTRUMENT_ID:
			return data.instrumentId;
		case AdjustPortfolioTableColumnHeader::ORIGIN_PORTFOLIO_LONG_POSITION:
			return data.originPortfolioLongPosition;
		case AdjustPortfolioTableColumnHeader::ORIGIN_PORTFOLIO_SHORT_POSITION:
			return data.originPortfolioShortPosition;
		case AdjustPortfolioTableColumnHeader::TARGET_PORTFOLIO_LONG_POSITION:
			return data.targetPortfolioLongPosition;
		case AdjustPortfolioTableColumnHeader::TARGET_PORTFOLIO_SHORT_POSITION:
			return data.targetPortfolioShortPosition;
		default:
			break;
		}
	}
	return QVariant();
}

bool AdjustPortfolioModel::setData(const QModelIndex &index, const QVariant &value, int role)
{
	if (role == Qt::EditRole)
	{
		auto column = static_cast<AdjustPortfolioTableColumnHeader>(index.column());
		auto &updateData = _data[index.row()];
		beginResetModel();
		switch (column)
		{
		case AdjustPortfolioTableColumnHeader::TARGET_PORTFOLIO_LONG_POSITION:
		{
			unsigned int newTargetLongPosition = value.toUInt();
			if (newTargetLongPosition > updateData.totalLongPosition)
			{
				updateData.targetPortfolioLongPosition = updateData.totalLongPosition;
				updateData.originPortfolioLongPosition = 0;
			}
			else
			{
				updateData.targetPortfolioLongPosition = newTargetLongPosition;
				updateData.originPortfolioLongPosition = updateData.totalLongPosition - updateData.targetPortfolioLongPosition;
			}
		}
			break;
		case AdjustPortfolioTableColumnHeader::TARGET_PORTFOLIO_SHORT_POSITION:
		{
			unsigned int newTargetShortPosition = value.toUInt();
			if (newTargetShortPosition > updateData.totalShortPosition)
			{
				updateData.targetPortfolioShortPosition = updateData.totalShortPosition;
				updateData.originPortfolioShortPosition = 0;
			}
			else
			{
				updateData.targetPortfolioShortPosition = newTargetShortPosition;
				updateData.originPortfolioShortPosition = updateData.totalShortPosition - updateData.targetPortfolioShortPosition;
			}
		}
			break;
		default:
			break;
		}
		endResetModel();
		return true;
	}
	return false;
}

Qt::ItemFlags AdjustPortfolioModel::flags(const QModelIndex &index) const
{
	auto column = static_cast<AdjustPortfolioTableColumnHeader>(index.column());
	switch (column)
	{
	case AdjustPortfolioTableColumnHeader::INSTRUMENT_ID:
	case AdjustPortfolioTableColumnHeader::ORIGIN_PORTFOLIO_LONG_POSITION:
	case AdjustPortfolioTableColumnHeader::ORIGIN_PORTFOLIO_SHORT_POSITION:
		return QAbstractTableModel::flags(index) ^ Qt::ItemIsSelectable;
	case AdjustPortfolioTableColumnHeader::TARGET_PORTFOLIO_LONG_POSITION:
	case AdjustPortfolioTableColumnHeader::TARGET_PORTFOLIO_SHORT_POSITION:
		return QAbstractTableModel::flags(index) | Qt::ItemFlag::ItemIsEditable;
	default:
		break;
	}
	return QAbstractTableModel::flags(index);
}

QString AdjustPortfolioModel::getAdjustData()
{
	QString ret;
	QTextStream ss(&ret);
	for (auto& data : _data)
	{
		auto& oldData = _initData[data.instrumentId];
		if (oldData.targetPortfolioLongPosition != data.targetPortfolioLongPosition
			|| oldData.targetPortfolioShortPosition != data.targetPortfolioShortPosition)
		{
			ss << data.instrumentId
				<< "|" << data.targetPortfolioLongPosition
				<< "|" << data.targetPortfolioShortPosition
				<< ";";
		}
	}
	return ret;
}

AdjustPortfolioDialog::AdjustPortfolioDialog(QStringList instrumentList_, int originPortfolioId_, QWidget *parent)
	: QDialog(parent)
{
	auto mainLayout = new QVBoxLayout(this);

	auto topLayout = new QHBoxLayout();
	auto& portfolioModel = PortfolioDataModel::getInstance();
	auto originPortfolio = portfolioModel.getPortfolioById(originPortfolioId_);
	auto originPortfolioLabel = new QLabel(QString("Origin portfolio: ") + originPortfolio->portfolioName);
	auto portfolios = portfolioModel.data();
	auto targetComboBox = new QComboBox();
	targetComboBox->setSizeAdjustPolicy(QComboBox::AdjustToContents);
	for (auto portfolio : portfolios)
	{
		if (portfolio.portfolioId != originPortfolioId_)
		{
			targetComboBox->addItem(portfolio.portfolioName);
		}
	}
	auto allSetPushbutton = new QPushButton("Set all to target", this);
	auto resetPushButton = new QPushButton("Reset", this);
	topLayout->addWidget(originPortfolioLabel);
	topLayout->addWidget(new QLabel("------> Target portfolio:"));
	topLayout->addWidget(targetComboBox);
	topLayout->addStretch(1);
	topLayout->addWidget(allSetPushbutton);
	topLayout->addWidget(resetPushButton);

	auto adjustTable = new QTableView(this);
	adjustTable->verticalHeader()->setDefaultSectionSize(20);
	auto targetPortfolioId = portfolioModel.getPortfolioIdByName(targetComboBox->currentText());
	auto adjustModel = new AdjustPortfolioModel(instrumentList_, originPortfolioId_, targetPortfolioId, this);
	adjustTable->setModel(adjustModel);

	auto buttonLayout = new QHBoxLayout();
	auto OKPushButton = new QPushButton("OK", this);
	buttonLayout->addStretch(1);
	buttonLayout->addWidget(OKPushButton);

	connect(targetComboBox, &QComboBox::currentTextChanged,
		[this, adjustModel, targetComboBox]()
	{
		auto targetPortfolioId = PortfolioDataModel::getInstance().getPortfolioIdByName(targetComboBox->currentText());
		adjustModel->reset(targetPortfolioId);
	});
	connect(allSetPushbutton, &QPushButton::clicked, adjustModel, &AdjustPortfolioModel::allSetToTarget);
	connect(resetPushButton, &QPushButton::clicked,
		[this, adjustModel, targetComboBox]()
	{
		auto targetPortfolioId = PortfolioDataModel::getInstance().getPortfolioIdByName(targetComboBox->currentText());
		adjustModel->reset(targetPortfolioId);
	});
	connect(OKPushButton, &QPushButton::clicked,
		[this, adjustModel, targetComboBox, originPortfolioId_]()
	{
		auto targetPortfolioId = PortfolioDataModel::getInstance().getPortfolioIdByName(targetComboBox->currentText());
		RiskSourceModel::getInstance().adjustPortfolio(originPortfolioId_, targetPortfolioId, adjustModel->getAdjustData());
		accept();
	});

	mainLayout->addLayout(topLayout);
	mainLayout->addWidget(adjustTable);
	mainLayout->addLayout(buttonLayout);

	resize(300, 250);
}
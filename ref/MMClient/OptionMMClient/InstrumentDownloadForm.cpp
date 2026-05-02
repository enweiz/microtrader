#include "InstrumentDownloadForm.h"
#include "InstrumentDataModel.h"
#include "MessageService.h"

#include <QStandardItem>

InstrumentDownloadForm::InstrumentDownloadForm(QMap<QString, QMap<QString, QVector<QString>>> const& exchangeAndUnderlyings_, QWidget *parent)
	: QWidget(parent)
{
	ui.setupUi(this);
	ui.columnView->setModel(&_model);
	ui.infoLabel->setText(QString("Total Contracts: %1").arg(InstrumentDataModel::getInstance().rowCount()));
	setupColumnView(exchangeAndUnderlyings_);
	ui.columnView->setColumnWidths({1, 1});
	ui.downloadPushButton->setEnabled(false);
	connect(ui.downloadPushButton, &QPushButton::clicked, this, &InstrumentDownloadForm::sendDownloadRequest);
	auto onDownloadingFinish = [this](RespondResult result)
	{
		if (result == RespondResult::RESPONSE_SUCCESS)
			ui.infoLabel->setText(QString("Download finished. Total Contracts: %1").arg(InstrumentDataModel::getInstance().rowCount()));
		else
			ui.infoLabel->setText(QString("Download failed. Total Contracts: %1").arg(InstrumentDataModel::getInstance().rowCount()));
	};
	auto onSelectionChange = [this](QItemSelection selected_, QItemSelection deselected_)
	{
		bool allValid = true;
		for (auto range : selected_)
		{
			for (auto index : range.indexes())
			{
				if (index.model()->hasChildren(index))
				{
					allValid = false;
					break;
				}
			}
		}
		if (allValid) ui.downloadPushButton->setEnabled(true);
		else ui.downloadPushButton->setEnabled(false);
	};
	connect(ui.columnView->selectionModel(), &QItemSelectionModel::selectionChanged, onSelectionChange);
	connect(&InstrumentDataModel::getInstance(), &InstrumentDataModel::downloadInstrumentByConditionFinish, this, onDownloadingFinish, Qt::QueuedConnection);
}

InstrumentDownloadForm::~InstrumentDownloadForm()
{
}

void InstrumentDownloadForm::setupColumnView(QMap<QString, QMap<QString, QVector<QString>>> const& platformExchangeAndUnderlyings_)
{
	auto platforms = platformExchangeAndUnderlyings_.keys();
	platforms.sort();
	for (auto platform : platforms)
	{
		QStandardItem *group = new QStandardItem(platform);
		auto exchanges = platformExchangeAndUnderlyings_[platform].keys();
		exchanges.sort();
		for (auto exchange : exchanges)
		{
			auto subGroup = new QStandardItem(exchange);
			group->appendRow(subGroup);
			auto underlyings = platformExchangeAndUnderlyings_[platform][exchange].toList();
			underlyings.sort();
			for (auto underlying : underlyings)
			{
				subGroup->appendRow(new QStandardItem(underlying));
			}
		}
		_model.appendRow(group);
	}
}

void InstrumentDownloadForm::sendDownloadRequest()
{
	auto selectedIndex = ui.columnView->selectionModel()->selectedIndexes();
	for (auto idx : selectedIndex)
	{
		auto exchangeIndex = idx.parent();
		auto platformIndex = exchangeIndex.parent();
		InstrumentDataModel::getInstance().downloadInstruments(PlatformIdText.key(platformIndex.data().toString()), ExchangeIdText.key(exchangeIndex.data().toString()), idx.data().toString());
	}
	ui.infoLabel->setText("Downloading...");
}

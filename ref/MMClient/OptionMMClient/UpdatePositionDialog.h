#pragma once

#include <QDialog>
#include <QStyledItemDelegate>
#include "DataTypes.h"
#include "ui_UpdatePositionDialog.h"

enum class UpdatePositionTableColumnHeader
{
	INSTRUMENT_ID,
	LONGSHORT,
	VOLUME,
	PRICE,
	OPEN_CLOSE,
	
	DATE_TIME,
	EXCHANGE_ID,
	PORTFOLIO_ID,
	PLATFORM_ID,
	STRATEGY_ID,

	END_OF_COLUMN,
};

struct UpdatePositionData
{
	QString instrumentId;
	ExchangeId exchangeId = ExchangeId::CZCE;
	QDateTime datetime;
	int portfolioId = 1;
	int strategyId = 1;
	PlatformId platformId = PlatformId::ESUNNY;
	LongShort longshort = LongShort::UNINITIALIZED;
	OpenClose openclose = OpenClose::OPEN;
	double price = 0.0;
	int volume = 0;
};
Q_DECLARE_METATYPE(std::shared_ptr<struct UpdatePositionData>)

class UpdatePositionModel : public QAbstractTableModel
{
public:
	UpdatePositionModel(QWidget *parent = Q_NULLPTR);
	virtual ~UpdatePositionModel() = default;

	int rowCount(const QModelIndex &parent = QModelIndex()) const override;
	int columnCount(const QModelIndex& parent = QModelIndex()) const override;
	QVariant data(const QModelIndex &index, int role) const override;
	QVariant headerData(int section, Qt::Orientation orientation, int role = Qt::DisplayRole) const override;
	bool setData(const QModelIndex &index, const QVariant &value, int role = Qt::EditRole);
	Qt::ItemFlags flags(const QModelIndex &index) const override;

	void addUpdatePosition(QString instrumentId_, int updatePosition_ = 0, double price_ = 0.0);
	void insertNewData();
	void deleteData(int rowIndex);
	QString getData();

private:
	const QMap<UpdatePositionTableColumnHeader, QString> headerText
	{
		{ UpdatePositionTableColumnHeader::INSTRUMENT_ID, "Instrument Id" },
		{ UpdatePositionTableColumnHeader::EXCHANGE_ID, "Exchange Id" },
		{ UpdatePositionTableColumnHeader::DATE_TIME, "Datetime" },
		{ UpdatePositionTableColumnHeader::PORTFOLIO_ID, "Portfolio Id" },
		{ UpdatePositionTableColumnHeader::STRATEGY_ID, "Strategy Id" },
		{ UpdatePositionTableColumnHeader::PLATFORM_ID, "Platform Id" },
		{ UpdatePositionTableColumnHeader::LONGSHORT, "LongShort" },
		{ UpdatePositionTableColumnHeader::PRICE, "price" },
		{ UpdatePositionTableColumnHeader::VOLUME, "volume" },
		{ UpdatePositionTableColumnHeader::OPEN_CLOSE, "OpenClose" },
	};

	QVector<UpdatePositionData> _data;
};

class UpdatePositionDelegate : public QStyledItemDelegate
{
	Q_OBJECT

public:
	UpdatePositionDelegate(QObject *parent = Q_NULLPTR) : QStyledItemDelegate(parent) {}

	QWidget* createEditor(QWidget *parent, const QStyleOptionViewItem &option, const QModelIndex &index) const;
	void setEditorData(QWidget *editor, const QModelIndex &index) const;
	void setModelData(QWidget *editor, QAbstractItemModel *model, const QModelIndex &index) const;
};

class UpdatePositionDialog : public QDialog, public Ui::UpdatePositionDialogClass
{
	Q_OBJECT

public:
	UpdatePositionDialog(QWidget *parent = Q_NULLPTR);
	virtual ~UpdatePositionDialog() = default;

	virtual void accept() override;
	void addUpdatePosition(QString instrumentId_, int updatePosition_ = 0, double price_ = 0.0);

private slots:
	void onAddButtonClicked();
	void onDeleteButtonClicked();

private:
	UpdatePositionModel* _model;
};
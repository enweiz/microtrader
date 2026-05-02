#pragma once

#include <QDialog>
#include <QTableView>
#include <QMap>

enum class AdjustPortfolioTableColumnHeader
{
	INSTRUMENT_ID,
	//INSTRUMENT_NAME,
	ORIGIN_PORTFOLIO_LONG_POSITION,
	ORIGIN_PORTFOLIO_SHORT_POSITION,
	TARGET_PORTFOLIO_LONG_POSITION,
	TARGET_PORTFOLIO_SHORT_POSITION,

	END_OF_COLUMN,
};

struct AdjustPortfolioData
{
	QString instrumentId;
	//QString instrumentName;
	unsigned int originPortfolioLongPosition = 0;
	unsigned int originPortfolioShortPosition = 0;
	unsigned int targetPortfolioLongPosition = 0;
	unsigned int targetPortfolioShortPosition = 0;

	unsigned int totalLongPosition = 0;
	unsigned int totalShortPosition = 0;
};

class AdjustPortfolioModel : public QAbstractTableModel
{
	Q_OBJECT

public:
	AdjustPortfolioModel(QStringList instrumentList_, int originPortfolioId_, int targetPortfolioId_, QWidget *parent = Q_NULLPTR);
	virtual ~AdjustPortfolioModel() = default;

	int rowCount(const QModelIndex &parent = QModelIndex()) const override;
	int columnCount(const QModelIndex& parent = QModelIndex()) const override;
	QVariant data(const QModelIndex &index, int role) const override;
	QVariant headerData(int section, Qt::Orientation orientation, int role = Qt::DisplayRole) const override;
	bool setData(const QModelIndex &index, const QVariant &value, int role = Qt::EditRole);
	Qt::ItemFlags flags(const QModelIndex &index) const override;

	void reset(int targetPortfolioId_);
	void allSetToTarget();
	QString getAdjustData();

private:
	const QMap<AdjustPortfolioTableColumnHeader,QString> headerText
	{
		{ AdjustPortfolioTableColumnHeader::INSTRUMENT_ID, "合约ID" },
		//{ AdjustPortfolioTableColumnHeader::INSTRUMENT_NAME, "合约名" },
		{ AdjustPortfolioTableColumnHeader::ORIGIN_PORTFOLIO_LONG_POSITION, "原组合多头寸" },
		{ AdjustPortfolioTableColumnHeader::ORIGIN_PORTFOLIO_SHORT_POSITION, "原组合空头寸" },
		{ AdjustPortfolioTableColumnHeader::TARGET_PORTFOLIO_LONG_POSITION, "目标组合多头寸" },
		{ AdjustPortfolioTableColumnHeader::TARGET_PORTFOLIO_SHORT_POSITION, "目标组合空头寸" },
	};

	int _originPortfolioId, _targetPortfolioId;
	QStringList _instrumentList;
	QVector<AdjustPortfolioData> _data;
	QMap<QString, AdjustPortfolioData> _initData;

	void initialize();
};

class AdjustPortfolioDialog : public QDialog
{
	Q_OBJECT

public:
	AdjustPortfolioDialog(QStringList instrumentList_, int originPortfolioId_, QWidget *parent = Q_NULLPTR);
	virtual ~AdjustPortfolioDialog() = default;
};
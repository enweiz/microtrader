#pragma once

#include <QStyledItemDelegate>
#include <QDialog>
#include <QTableWidget>
#include <QAbstractTableModel>
#include <QComboBox>
#include <QList>
#include <vector>

#include "ResizableTableView.h"

static QList<int> SChangeList{ -21, -11, -4, -2, -1, 0, 1, 2, 4, 11, 21 };
static QList<int> volChangeList{ -10, -9, -8, -7, -6, -5, -4, -3, -2, -1, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10 }; 

struct RiskMatrixDetailData
{
	QString instrumentId = "";
	int pnlChange = 0;
};

enum class RiskMatrixDetailColumnHeader
{
	INSTRUMENT_ID,
	PNL_CHANGE,

	Count
};

class RiskMatrixDetailModel : public QAbstractTableModel
{
	Q_OBJECT

public:
	RiskMatrixDetailModel(QString underlying_, int SChangePercent_, int volChangePercent_, QObject *parent = Q_NULLPTR);
	virtual ~RiskMatrixDetailModel() = default;

	int rowCount(const QModelIndex &parent = QModelIndex()) const override;
	int columnCount(const QModelIndex &parent = QModelIndex()) const override;
	QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
	QVariant headerData(int section, Qt::Orientation orientation, int role = Qt::DisplayRole) const override;

	static const QMap<RiskMatrixDetailColumnHeader, QString> headerText;

public slots:
	void refresh(QString, int, int);

private:
	QVector<RiskMatrixDetailData> _data;

	QString _underlying;
	int _SChangePercent;
	int _volChangePercent;
};

class RiskMatrixDetailDialog : public QDialog
{
	Q_OBJECT

public:
	RiskMatrixDetailDialog(QString underlying_, int SChangePercent_, int volChangePercent_, QWidget *parent = Q_NULLPTR);
	virtual ~RiskMatrixDetailDialog() = default;

private:
	ResizableTableView* _detailTable = Q_NULLPTR;
};

class RiskMatrixDelegate : public QStyledItemDelegate
{
	Q_OBJECT

public:
	RiskMatrixDelegate(QObject *parent = Q_NULLPTR) :QStyledItemDelegate(parent) {}
	virtual ~RiskMatrixDelegate() = default;

	bool editorEvent(QEvent *event, QAbstractItemModel *model, const QStyleOptionViewItem &option, const QModelIndex &index);
	void cleanupWindows();

private:
	QVector<RiskMatrixDetailDialog*> _detailDialogs;
};

class RiskMatrix : public QDialog
{
	Q_OBJECT

public:
	RiskMatrix(QWidget *parent = Q_NULLPTR);
	virtual ~RiskMatrix() = default;

	QString getUnderlying();
	void closeEvent(QCloseEvent *event) override;

private slots:
	void refresh();
	void onRefreshButtonClicked();
	void onExchangeFilterCurrentChange(const QString &);
	void onUnderlyingFilterCurrentChange(const QString &);

private:
	QTableWidget* _riskTable = Q_NULLPTR;
	QComboBox *_exchangeFilterComboBox = Q_NULLPTR;
	QComboBox *_underlyingFilterComboBox = Q_NULLPTR;

	RiskMatrixDelegate* _delegateModel = Q_NULLPTR;
};
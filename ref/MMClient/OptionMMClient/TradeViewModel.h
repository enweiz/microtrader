#pragma once

#include <QAbstractTableModel>
#include <QTime>
#include <QMenu>
#include <qtableview.h>
#include "ui_SelectColumn.h"
#include "MessageService.h"

class TradeViewModel : public QAbstractTableModel
{
	Q_OBJECT

signals:
	void requestMessage(std::string msg);

public slots:
	void onTradeGet(QString Trade);
	void OnCustomContextMenuRequested(const QPoint& pos);

public:
	TradeViewModel(QObject *parent);
	~TradeViewModel();

	int rowCount(const QModelIndex &parent = QModelIndex()) const override;
	int columnCount(const QModelIndex &parent = QModelIndex()) const override;
	QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
	QVariant headerData(int section, Qt::Orientation orientation, int role = Qt::DisplayRole) const override;
	void getTradeList();
	static const QVector<QString>& getColumnHeaders();

private:
	static const QVector<QString> _headers;

	QVector<TradeData> _data;
	QMenu *m_menu;
	QTableView *m_parent;
};

#pragma once

#include <QAbstractTableModel>
#include <QDateTime>
#include <QTime>
#include <QMenu>
#include <qtableview.h>

#include "ui_SelectColumn.h"
#include "MessageService.h"



class TradingPageViewModel : public QAbstractTableModel
{
	Q_OBJECT

signals:
	void requestMessage(std::string msg);
	void instrumentsInitialized();

	public slots:
	void OnCustomContextMenuRequested(const QPoint& pos);

public:
	TradingPageViewModel(QObject *parent);
	virtual ~TradingPageViewModel() = default;


private:
	static const QVector<QString> columnHeaders;

	mutable QVector<QVector<QColor>> _tableBackgroundColor;

	QVector<int> _callRows;

	bool _isCallPutParing = true;

	static const QMap<OrderStatus, QString> _orderStatusEnumLookup;


	QMenu *m_menu;
	QTableView *m_parent;
};

#pragma once

#include <QTreeView>
#include <QPushButton>
#include <QLabel>
#include <QTimer>

#include "ObligationStaterModel.h"
#include "FramelessDialog.h"

enum class ObligationStaterActionIndex
{
	SAVE_COLUMN_LAYOUT,
	SELECT_COLUMNS,
};

class ObligationStaterTreeView : public QTreeView
{
	Q_OBJECT

public:
	ObligationStaterTreeView(QWidget *parent = nullptr);
	virtual ~ObligationStaterTreeView() = default;

public slots:
	void onSaveColumn();
	void selectShowColumns();

private slots:
	void onCustomTableContextMenuRequest(QPoint pos_);
};

class ObligationStaterDialog : public FramelessDialog
{
	Q_OBJECT

public:
	static ObligationStaterDialog& getInstance()
	{
		static ObligationStaterDialog instance;
		return instance;
	}
	virtual ~ObligationStaterDialog() = default;

	QVector<QAction*> _actionVector;
	QPushButton *_actionButton = nullptr;
	QVector<QString> _actionNames
	{
		"Save Column Layout",
		"Select Columns",
	};

private:
	ObligationStaterDialog(QWidget *parent = Q_NULLPTR);
	ObligationStaterDialog(ObligationStaterDialog const& other_) = delete;
	ObligationStaterDialog(ObligationStaterDialog& other_) = delete;
	ObligationStaterDialog& operator=(ObligationStaterDialog const& rhs_) = delete;

	QTimer* exchangeTimer = Q_NULLPTR;
	QMap<ExchangeId, QLabel*> _currentExchangeTimes;
	ObligationStaterTreeView* _tree = Q_NULLPTR;
};
#pragma once

#include <QWidget>
#include <QPushButton>
#include <QLabel>
#include <QCheckBox>
#include <QVector>
#include <QString>
#include <QAction>
#include <QMap>
#include <QTableView>
#include <QAbstractTableModel>

#include "ui_StrategyForm.h"
#include "FramelessDialog.h"

class StrategyForm : public FramelessDialog
{
	Q_OBJECT

public:
	static StrategyForm& getInstance()
	{
		static StrategyForm instance;
		return instance;
	}
	virtual ~StrategyForm() = default;

	void createMenuButton();
	void createButtons();
	void createStrategyTable();
	void createLayout();

private:
	StrategyForm(QWidget *parent = Q_NULLPTR);
	StrategyForm(StrategyForm const& other_) = delete;
	StrategyForm(StrategyForm& other_) = delete;
	StrategyForm& operator=(StrategyForm const& rhs_) = delete;

	Ui::StrategyForm ui;

	QPushButton *_menuButton = Q_NULLPTR;
	QTableView *_strategyTable = Q_NULLPTR;
	QPushButton *_startButton = Q_NULLPTR;
	QPushButton *_stopButton = Q_NULLPTR;
	QPushButton *_autoApplyButton = Q_NULLPTR;
	QPushButton *_autoApplyFutureButton = Q_NULLPTR;
	QCheckBox *_filterUnaliveStrategyCheckBox = Q_NULLPTR;

	QModelIndexList _selected;

	QVector<QString> _actionNames
	{
		"Save Column Layout",
		"Select Columns",
		"Add Strategy"
	};
	QMap<QString, QAction*> _actionWidgets;

signals:
	void strategiesStarted(const QList<QModelIndex> &selectedIndexes_) const;
	void strategiesStopped(const QList<QModelIndex> &selectedIndexes_) const;

private slots:
	void onAddStrategyActionTigger();
	void onSaveColumn();
	void onSelectShowColumns();
};

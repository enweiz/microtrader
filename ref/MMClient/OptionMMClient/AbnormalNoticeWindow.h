#pragma once

#include <QTableView>
#include <QCheckBox>

#include "TradingPageFormMini.h"
#include "AbnormalNoticeDataModel.h"
#include "FramelessDialog.h"
#include "ResizableTableView.h"

enum class AbnormalNoticeActionIndex
{
	SAVE_COLUMN_LAYOUT,
	SELECT_COLUMNS
};

class AbnormalNoticeTableView : public ResizableTableView
{
	Q_OBJECT

public:
	AbnormalNoticeTableView(QWidget *parent = Q_NULLPTR);
	virtual ~AbnormalNoticeTableView() = default;

public slots:
	void onSaveColumn();
	void selectShowColumns();
};

class AbnormalNoticeWindow : public FramelessDialog
{
	Q_OBJECT

public:
	static AbnormalNoticeWindow& getInstance()
	{
		static AbnormalNoticeWindow instance;
		return instance;
	}
	virtual ~AbnormalNoticeWindow() = default;

private slots:
	void onNoticeTypeTrigger(bool checked_);

signals:
	void allNoticeTypeSelected();
	void noneNoticeTypeSelected();
	void noticeTypeFilterAdd(const AbnormalNoticeType &type_);
	void noticeTypeFilterRemove(const AbnormalNoticeType &type_);

private:
	AbnormalNoticeWindow(QWidget *parent = Q_NULLPTR);
	AbnormalNoticeWindow(AbnormalNoticeWindow const& other_) = delete;
	AbnormalNoticeWindow(AbnormalNoticeWindow& other_) = delete;
	AbnormalNoticeWindow& operator=(AbnormalNoticeWindow const& rhs_) = delete;

	void createTable();

	QMap<QString, AbnormalNoticeType> _noticeTypeNametoTypeMap;
	QVector<QAction*> _noticeTypeToggleActionVector;
	AbnormalNoticeTableView *_tableView;
	QAction *checkAllNoticeTypeAction;
	QAction *checkNoneNoticeTypeAction;
	QCheckBox *filterHandledNoticeCheckBox;

	QVector<QAction*> _actionVector;
	QVector<QString> _actionNames
	{
		"Save Column Layout",
		"Select Columns"
	};
};
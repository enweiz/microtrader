#pragma once

#include <QDialog>
#include <QColumnView>
#include <QPushButton>
#include "ui_InstrumentViewer.h"
#include "InstrumentDownloadForm.h"

class InstrumentViewer : public QDialog
{
	Q_OBJECT

public:
	InstrumentViewer(QWidget *parent = Q_NULLPTR);
	virtual ~InstrumentViewer() = default;

private:
	void createColumnView();
	void createMenuButton();
	void createLayout(); 
	void closeEvent(QCloseEvent *event) override;
	QColumnView *_columnView;

private slots:
	void customTableContextMenuRequested(QPoint pos_);
	void onDoubleClick(const QModelIndex index_);
	void onAddInstrumentClick();
	//void downLoadAllInstruments();
	//void downLoadOneInstrument();
	//void deleteOneInstrument();
	//void deleteAllInstruments();
	//void OnDownLoadAllInstrumentsRespondGet(QString qs);
	//void OnDownLoadConditionInstrumentsRespondGet(QString qs);
	//void OnDeleteAllInstrumentsRespondGet(QString qs);
	//void OnDeleteConditionInstrumentsRespondGet(QString qs);

private:
	QPushButton *_menuButton = Q_NULLPTR;
	Ui::InstrumentViewer ui;

	InstrumentDownloadForm* _downloadForm = Q_NULLPTR;
};

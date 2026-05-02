#pragma once

#include <QWidget>
#include <QString>
#include <QMap>
#include <QVector>
#include <QStandardItemModel>

#include "ui_InstrumentDownloadForm.h"

class InstrumentDownloadForm : public QWidget
{
	Q_OBJECT

public:
	InstrumentDownloadForm(QMap<QString, QMap<QString, QVector<QString>>> const& exchangeAndUnderlyings_, QWidget *parent = Q_NULLPTR);
	~InstrumentDownloadForm();

private:
	Ui::InstrumentDownloadForm ui;
	QStandardItemModel _model;

	void setupColumnView(QMap<QString, QMap<QString, QVector<QString>>> const& exchangeAndUnderlyings_);
private slots:
	void sendDownloadRequest();
};

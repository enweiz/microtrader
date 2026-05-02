#pragma once
#include <QDialog>
#include <QProgressBar>
#include <QLabel>

class LoadingDialog : public QDialog
{
	Q_OBJECT

public:
	LoadingDialog(QWidget *parent = Q_NULLPTR);
	virtual ~LoadingDialog() = default;

	void setHintProgress(QString hint_, int percent_);

private:
	QProgressBar *_progressBar = Q_NULLPTR;
	QLabel *_hintLabel = Q_NULLPTR;
};
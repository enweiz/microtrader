#include "LoadingDialog.h"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QPushButton>

LoadingDialog::LoadingDialog(QWidget *parent) : QDialog(parent)
{
	auto mainLayout = new QVBoxLayout();

	_hintLabel = new QLabel("Now loading...", this);
	_progressBar = new QProgressBar(this);
	_progressBar->setOrientation(Qt::Horizontal);
	_progressBar->setRange(0, 100);

	auto cancelButton = new QPushButton("Cancel", this);
	auto buttonLayout = new QHBoxLayout();
	buttonLayout->addStretch();
	buttonLayout->addWidget(cancelButton);
	buttonLayout->addStretch();

	mainLayout->addWidget(_hintLabel);
	mainLayout->addWidget(_progressBar);
	mainLayout->addLayout(buttonLayout);

	setLayout(mainLayout);
	setWindowTitle("Loading");

	connect(cancelButton, &QPushButton::clicked, this, []() { exit(1); });
}

void LoadingDialog::setHintProgress(QString hint_, int percent_)
{
	_hintLabel->setText(hint_);
	_progressBar->setValue(percent_);
}
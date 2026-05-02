#include "SoundSetDialog.h"
#include "SoundService.h"

#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QCheckBox>
#include <QLabel>
#include <QPushButton>

SoundSetDialog::SoundSetDialog(QWidget *parent) : QDialog(parent)
{
	auto mainLayout = new QVBoxLayout();

	auto hintLabel = new QLabel("Sound Set:");
	auto beatCheckBox = new QCheckBox("Trade Beat");
	auto beatedCheckBox = new QCheckBox("Trade Beated");
	auto quoteRequestCheckBox = new QCheckBox("Quote Request");
	auto abnormalWarningCheckBox = new QCheckBox("Abnormal Warning");
	auto autoStopWarningCheckBox = new QCheckBox("Auto Stop Warning");

	auto buttonLayout = new QHBoxLayout();
	auto OKButton = new QPushButton("OK");
	auto cancelButton = new QPushButton("cancel");
	buttonLayout->addWidget(OKButton);
	buttonLayout->addWidget(cancelButton);

	mainLayout->addWidget(hintLabel);
	mainLayout->addWidget(beatCheckBox);
	mainLayout->addWidget(beatedCheckBox);
	mainLayout->addWidget(quoteRequestCheckBox);
	mainLayout->addWidget(abnormalWarningCheckBox);
	mainLayout->addWidget(autoStopWarningCheckBox);
	mainLayout->addLayout(buttonLayout);
	setLayout(mainLayout);

	setWindowTitle("Sound Set");
	adjustSize();

	int soundSet = SoundService::getInstance().getSoundSet();
	beatCheckBox->setChecked(soundSet & 1);
	beatedCheckBox->setChecked(soundSet & 1 << 1);
	quoteRequestCheckBox->setChecked(soundSet & 1 << 2);
	abnormalWarningCheckBox->setChecked(soundSet & 1 << 3);
	autoStopWarningCheckBox->setChecked(soundSet & 1 << 4);

	connect(OKButton, &QPushButton::clicked, this, [=]() {
		int modeSet = int(beatCheckBox->isChecked()) | int(beatedCheckBox->isChecked()) << 1 | int(quoteRequestCheckBox->isChecked()) << 2 | int(abnormalWarningCheckBox->isChecked()) << 3 | int(autoStopWarningCheckBox->isChecked()) << 4;
		SoundService::getInstance().setSound(modeSet);
		accept();
	});
	connect(cancelButton, &QPushButton::clicked, this, &QDialog::reject);
}
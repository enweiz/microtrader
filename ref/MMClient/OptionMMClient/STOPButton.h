#pragma once

#include <QDialog>
#include "ui_STOPButton.h"

class StopButton : public QDialog, public Ui::StopButtonClass
{
	Q_OBJECT

public:
	StopButton(QWidget *parent = Q_NULLPTR);
	~StopButton() {}
};
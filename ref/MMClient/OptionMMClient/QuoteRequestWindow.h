#pragma once

#include "FramelessDialog.h"
#include "ui_QuoteRequestWindow.h"

class QuoteRequestWindow : public FramelessDialog
{
	Q_OBJECT

public:
	QuoteRequestWindow(QWidget *parent = Q_NULLPTR);
	virtual ~QuoteRequestWindow() = default;

private:
	Ui::QuoteRequestWindow ui;
};

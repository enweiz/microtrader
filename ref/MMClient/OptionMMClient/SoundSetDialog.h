#pragma once

#include <Qdialog>

class SoundSetDialog : public QDialog
{
	Q_OBJECT

public:
	SoundSetDialog(QWidget *parent = Q_NULLPTR);
	virtual ~SoundSetDialog() = default;
};
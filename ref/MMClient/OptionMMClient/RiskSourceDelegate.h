#pragma once

#include <QStyledItemDelegate>
#include <QSettings>

class RiskSourceDelegate : public QStyledItemDelegate
{
	Q_OBJECT

public:
	RiskSourceDelegate(QWidget *parent = 0);
	
	void initStyleOption(QStyleOptionViewItem *option, const QModelIndex &index) const override;

private:
	QString m_iniFilePath;
	QSettings* _settings = Q_NULLPTR;
};

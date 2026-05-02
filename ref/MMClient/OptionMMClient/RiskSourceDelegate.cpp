#include "RiskSourceDelegate.h"
#include "functions.h"
#include "RiskSourceModel.h"
#include <QSettings>
#include <QDir>

#include <QLocale>

RiskSourceDelegate::RiskSourceDelegate(QWidget *parent) :
	QStyledItemDelegate(parent)
{
	_settings = new QSettings(CONFIG_FILE_PATH, QSettings::IniFormat);
}

void RiskSourceDelegate::initStyleOption(QStyleOptionViewItem *option, const QModelIndex &index) const
{
	QStyledItemDelegate::initStyleOption(option, index);

	int size = _settings->beginReadArray("RiskForm/colors");
	if (index.column() < size)
	{
		_settings->setArrayIndex(index.column());

		option->palette.setColor(QPalette::Text, _settings->value("foreground").value<QColor>());
		option->backgroundBrush = QBrush(_settings->value("background").value<QColor>());
	}
	_settings->endArray();
	auto columnType = static_cast<RiskColumn>(index.column());
	switch (columnType)
	{
	case RiskColumn::NETPOSITION:
	case RiskColumn::LONGPOSITION:
	case RiskColumn::SHORTPOSITION:
	case RiskColumn::SKEWCASHDELTA:
	case RiskColumn::SKEWCASHGAMMA:
	case RiskColumn::VEGA:
	case RiskColumn::THETA:
	case RiskColumn::SLOPE:
	case RiskColumn::MARKETPOSITIONPNL:
	case RiskColumn::MARKETTRADINGPNL:
	case RiskColumn::THEORETICALPOSITIONPNL:
	case RiskColumn::THEORETICALTRADINGPNL:
	case RiskColumn::THEORETICALPRERESETPOSITIONPNL:
	case RiskColumn::THEORETICALPRORESETTRADINGPNL:
		option->text = QLocale(QLocale::Chinese).toCurrencyString(index.data().toInt(), " ");
		option->displayAlignment = Qt::AlignRight;
		break;
	default:
		break;
	}
}
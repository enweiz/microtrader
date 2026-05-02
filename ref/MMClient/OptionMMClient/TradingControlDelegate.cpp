#include "TradingControlDelegate.h"
#include "Functions.h"
#include "InstrumentDataModel.h"
#include "TradingControlParingProxyModel.h"
#include <QHeaderView>
#include <cmath>

TradingControlDelegate::TradingControlDelegate(QObject *parent)
	: QStyledItemDelegate(parent)
{

}

TradingControlDelegate::~TradingControlDelegate()
{
}

void TradingControlDelegate::initStyleOption(QStyleOptionViewItem *option, const QModelIndex &index) const
{
	option->displayAlignment = Qt::AlignCenter;

	int paringColumnNum = TradingControlParingProxyModel::getCallPutParingColumn(index.column());
	auto pairingColumn = static_cast<InstrumentColumnHeader>(paringColumnNum);
	switch (pairingColumn)
	{
	case InstrumentColumnHeader::INSTRUMENT_ID:
		option->text = index.data().toString();
		break;
	case InstrumentColumnHeader::STRIKE:
		option->text = QString::number(index.data().toDouble(), 'f', 3);
		break;
	default:
		break;
	}
}

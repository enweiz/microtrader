#include "TradingPageViewModel.h"
#include "OptionPricingUtilities.h"
#include <sstream>
#include <QColor>
#include <QTimer>

using namespace Qt;

const QVector<QString> TradingPageViewModel::columnHeaders =
{
	"QT#Max_b",
	"QT#b",
	"m",
	"Status(bid)",
	"Own b#",
	"Own b",
	"Bid#",
	"Bid",
	"FeedCode",
	"Ask",
	"Ask#",
	"Own a",
	"Own a#",
	"Status(ask)",
	"m",
	"QT#a",
	"QT#Max_a",
	"OrderID(bid)",
	"OrderID(ask)",
	"L.Pos",
	"S.Pos",
	"underlying",
	"strike",
	"expiry",
	"type",
	"retry(max)",
	"retry",
	"ErrorID",
	"Lots",
	"Time",
	"Multiplier",
	"Exchange",
	"PairIndex",
	"Theo.Vol.",
	"Theo"
};

TradingPageViewModel::TradingPageViewModel(QObject *parent)
	: QAbstractTableModel(parent)
{

	connect(parent, SIGNAL(customContextMenuRequested(const QPoint&)), this, SLOT(OnCustomContextMenuRequested(const QPoint&)));

	m_parent = (QTableView*)parent;
	m_menu = new QMenu();

	QAction* actionAdd = m_menu->addAction("...");
}

void TradingPageViewModel::OnCustomContextMenuRequested(const QPoint& pos)
{
	if (m_menu)
	{
		m_menu->exec(QCursor::pos());
	}
}

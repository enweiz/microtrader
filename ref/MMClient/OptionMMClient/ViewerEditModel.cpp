#include "ViewerEditModel.h"
#include "OptionPricingUtilities.h"
#include "functions.h"
#include "MessageService.h"

#include <sstream>


using namespace Qt;
using namespace std;

ViewerEditModel::ViewerEditModel(QString instrumentid, QObject *parent)
    : QAbstractTableModel(parent)
{
	setData(instrumentid);
}

ViewerEditModel::~ViewerEditModel()
{
}

int ViewerEditModel::rowCount(const QModelIndex &parent) const
{
    return _data.size();
}
int ViewerEditModel::columnCount(const QModelIndex &parent) const
{
    return _headers.size();
}
QVariant ViewerEditModel::data(const QModelIndex &index, int role) const
{
    if (role == DisplayRole || role == EditRole)
    {
        auto rowData = _data[index.row()];
        switch (index.column())
        {
        case 0:
            return rowData.key;
            break;
        case 1:
            return rowData.value;
            break;
        default:
            break;
        }

    }
    return QVariant();
}

QVariant ViewerEditModel::headerData(int section, Qt::Orientation orientation, int role) const
{
    if (role == DisplayRole)
    {
        if (orientation == Horizontal)
        {
            return _headers[section];
        }
    }
    return QVariant();
}

void ViewerEditModel::setData(QString instrumentid)
{
	shared_ptr<InstrumentData> curdata = InstrumentDataModel::getInstance().getInstrumentById(instrumentid);
	if (nullptr == curdata)
	{
		return;
	}

	beginInsertRows(QModelIndex(), 0, 1);

    ViewerEditData edit;
	edit.key = "instrumentId";
	edit.value = curdata->instrumentId;
    _data.push_back(edit);

	edit.key = "instrumentName";
	edit.value = curdata->instrumentName;
	_data.push_back(edit);

	edit.key = "expiryDate";
	edit.value = curdata->expiryDate.toString("yyyyMMdd");
	_data.push_back(edit);

	edit.key = "kind";
	edit.value = curdata->kind == CallPut::CALL ? "CALL" : "PUT";
	_data.push_back(edit);

	edit.key = "strike";
	edit.value = QString::number(curdata->strike);
	_data.push_back(edit);

	edit.key = "multiplier";
	edit.value = QString::number(curdata->multiplier);
	_data.push_back(edit);

	edit.key = "underlyingId";
	edit.value = curdata->underlyingId;
	_data.push_back(edit);

	edit.key = "longposition";
	edit.value = QString::number(curdata->longPosition);
	_data.push_back(edit);

	edit.key = "shortposition";
	edit.value = QString::number(curdata->shortPosition);
	_data.push_back(edit);

	edit.key = "precloseprice";
	edit.value = QString::number(curdata->preClosePrice);
	_data.push_back(edit);

	edit.key = "presettleprice";
	edit.value = QString::number(curdata->preSettlePrice);
	_data.push_back(edit);

	edit.key = "mintick";
	edit.value = QString::number(curdata->mintick, 'f');
	_data.push_back(edit);

	edit.key = "exchangeId";
	edit.value = ExchangeIdText[curdata->exchangeId];
	_data.push_back(edit);

	//edit.key = "bidsidetradesallowed";
	//edit.value = curdata->bidSideAllowed;
	//_data.push_back(edit);

	//edit.key = "asksidetradesallowed";
	//edit.value = data.asksidetradesallowed;
	//_data.push_back(edit);

	edit.key = "sensitivity";
	edit.value = QString::number(curdata->sensitivity[0]);
	_data.push_back(edit);

	//edit.key = "lots";
	//edit.value = data.lots;
	//_data.push_back(edit);

	edit.key = "volatilitybidspread";
	edit.value = QString::number(curdata->volatilityBidSpread[0]);
	_data.push_back(edit);

	edit.key = "volatilityaskspread";
	edit.value = QString::number(curdata->volatilityAskSpread[0]);
	_data.push_back(edit);

	edit.key = "basebidspread";
	edit.value = QString::number(curdata->baseBidSpread[0]);
	_data.push_back(edit);

	edit.key = "baseaskspread";
	edit.value = QString::number(curdata->baseAskSpread[0]);
	_data.push_back(edit);

	//edit.key = "baseoffset";
	//edit.value = QString::number(curdata->baseOffset);
	//_data.push_back(edit);

	edit.key = "theoreticalvolatility";
	edit.value = QString::number(curdata->theoreticalVolatility, 'f');
	_data.push_back(edit);

	edit.key = "offsetadjustment";
	edit.value = QString::number(curdata->offsetAdjustment);
	_data.push_back(edit);

	edit.key = "volatilityadjustment";
	edit.value = QString::number(curdata->volatilityAdjustment);
	_data.push_back(edit);

	edit.key = "bidoffset";
	edit.value = QString::number(curdata->bidOffset);
	_data.push_back(edit);

	edit.key = "askoffset";
	edit.value = QString::number(curdata->askOffset);
	_data.push_back(edit);

	edit.key = "baseinstrumentid";
	edit.value = curdata->baseInstrumentId;
	_data.push_back(edit);

    endInsertRows();
}

bool ViewerEditModel::setData(const QModelIndex &index, const QVariant &value, int role)
{
	if (!index.isValid() || role != Qt::EditRole) 
	{
		return false;
	}

	emit dataChanged(index, index);
	return true;
}

Qt::ItemFlags ViewerEditModel::flags(const QModelIndex &index) const
{
	Qt::ItemFlags flags = QAbstractItemModel::flags(index);
	if (0 < index.row())
	{
		flags |= Qt::ItemIsEditable;
	}
		
	return flags;
}

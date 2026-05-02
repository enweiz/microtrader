/*************************************************************************
	> File Name: OptionMarketMakerSystem/RisckControlModule.cpp
	> Author: Tan Zehuan
	> Mail: tanzehuan@csc.com.cn 
	> Created Time: Mon 31 Dec 2018 03:55:43 PM CST
 ************************************************************************/

#include "RiskControlModule.h"
#include "functions.h"
#include "RiskControllerManager.h"
#include "InstrumentManager.h"

using namespace std;

RiskControlModule::RiskControlModule()
{
    _riskControlRunningFlag = true;
    _riskControlFuture = async(launch::async, &RiskControlModule::run, this);
}

RiskControlModule::~RiskControlModule()
{
    _riskControlRunningFlag = false;
}

bool RiskControlModule::enqueue(OrderQuoteExec const& orderQuoteExec_) noexcept
{
    return _preCheckQueue.enqueue(orderQuoteExec_);
}

bool RiskControlModule::dequeue(OrderQuoteExec & orderQuoteExec_) noexcept
{
    return _postCheckQueue.try_dequeue(orderQuoteExec_);
}

void RiskControlModule::run() noexcept
{
	OrderQuoteExec orderQuoteExec;
    while (_riskControlRunningFlag)
    {
        if (_preCheckQueue.try_dequeue(orderQuoteExec))
        {
            visit([this](auto&& arg){return doRiskControl(arg);}, orderQuoteExec);
        }
    }
}

void RiskControlModule::doRiskControl(Order & order_) noexcept
{
    if(order_.exchangeId == UNKNOWN_EXCHANGE || order_.exchangeId == EXCHANGE_UNINITIALIZED)
    {
        int instrumentIndex = hashInstrumentId(order_.instrumentId);
        auto instruments = InstrumentManager::getInstance().getInstruments();
        auto instrumentsSize = InstrumentManager::getInstance().getInstrumentsSize();
        if (instrumentIndex < 0 || instrumentIndex >= instrumentsSize)
        {
            return;
        }
        order_.exchangeId = instruments[instrumentIndex].exchangeId;
    }
    switch(order_.orderStatus)
    {
        case PENDING_ADD:
            if (riskControlCheck(order_))
            {
                updatePriceTable(order_);
            }
            else
            {
                order_.orderStatus = INSERT_FAILED;
            }
            _postCheckQueue.enqueue(order_);
            break;
        case FILLED:
        case DELETED:
        case PARTIAL_DELETED:
        case INSERT_FAILED:
            updatePriceTable(order_);
            break;
        case PENDING_DELETE:
            _postCheckQueue.enqueue(order_);
            break;
        default:
            break;
    }
}

void RiskControlModule::doRiskControl(Quote & quote_) noexcept
{
    if(quote_.exchangeId == UNKNOWN_EXCHANGE || quote_.exchangeId == EXCHANGE_UNINITIALIZED)
    {
        int instrumentIndex = hashInstrumentId(quote_.instrumentId);
        auto instruments = InstrumentManager::getInstance().getInstruments();
        auto instrumentsSize = InstrumentManager::getInstance().getInstrumentsSize();
        if (instrumentIndex < 0 || instrumentIndex >= instrumentsSize)
        {
            return;
        }
        quote_.exchangeId = instruments[instrumentIndex].exchangeId;
    }
    switch(quote_.quoteStatus)
    {
    case PENDING_ADD:
        if (riskControlCheck(quote_))
        {
            updatePriceTable(quote_);
        }
        else
        {
            quote_.quoteStatus = INSERT_FAILED;
        }
        _postCheckQueue.enqueue(quote_);
        break;
    case FILLED:
    case DELETED:
    case PARTIAL_DELETED:
    case INSERT_FAILED:
        updatePriceTable(quote_);
        break;
    case PENDING_DELETE:
        _postCheckQueue.enqueue(quote_);
        break;
    default:
        break;
    }
}

void RiskControlModule::doRiskControl(Exec & exec_) noexcept
{
	if (exec_.exchangeId == UNKNOWN_EXCHANGE || exec_.exchangeId == EXCHANGE_UNINITIALIZED)
	{
		int instrumentIndex = hashInstrumentId(exec_.instrumentId);
		auto instruments = InstrumentManager::getInstance().getInstruments();
		auto instrumentsSize = InstrumentManager::getInstance().getInstrumentsSize();
		if (instrumentIndex < 0 || instrumentIndex >= instrumentsSize)
		{
			return;
		}
		exec_.exchangeId = instruments[instrumentIndex].exchangeId;
	}
	switch (exec_.execStatus)
	{
	case PENDING_ADD:
		if (!riskControlCheck(exec_))
		{
			exec_.execStatus = INSERT_FAILED;
		}
		_postCheckQueue.enqueue(exec_);
		break;
	case PENDING_DELETE:
		_postCheckQueue.enqueue(exec_);
		break;
	default:
		break;
	}
}

bool RiskControlModule::selfTradeCheck(Order & order_) const noexcept
{
    int instrumentIndex = hashInstrumentId(order_.instrumentId);
    auto &bidOrderPriceTable = _bidOrderPriceTableByInstrument[instrumentIndex];
    auto &askOrderPriceTable = _askOrderPriceTableByInstrument[instrumentIndex];
    auto &bidQuotePriceTable = _bidQuotePriceTableByInstrument[instrumentIndex];
    auto &askQuotePriceTable = _askQuotePriceTableByInstrument[instrumentIndex];
    switch(order_.longShort)
    {
    case LONG_:
        if (!askOrderPriceTable.empty() && order_.orderPrice >= askOrderPriceTable.begin()->first)   // 如果自成交
        {
            sprintf(order_.errorMessage, 
                    "Self Trade:Bid[%d@%d] crossed Order Ask[%d@%d]", 
                    order_.internalOrderId,
                    order_.orderPrice,
                    *(askOrderPriceTable.begin()->second.begin()),
                    askOrderPriceTable.begin()->first);
            return false;
        }
        else if (!askQuotePriceTable.empty() && order_.orderPrice >= askQuotePriceTable.begin()->first)   // 如果自成交
        {
            sprintf(order_.errorMessage, 
                    "Self Trade:Bid[%d@%d] crossed Quote Ask[%d@%d]", 
                    order_.internalOrderId,
                    order_.orderPrice,
                    *(askQuotePriceTable.begin()->second.begin()),
                    askQuotePriceTable.begin()->first);
            return false;
        }
        else
        {
            return true;
        }
        break;
    case SHORT_:
        if (!bidOrderPriceTable.empty() && order_.orderPrice <= bidOrderPriceTable.rbegin()->first)
        {
            sprintf(order_.errorMessage, 
                    "Self Trade:Ask[%d@%d] crossed Order Bid[%d@%d]", 
                    order_.internalOrderId,
                    order_.orderPrice,
                    *(bidOrderPriceTable.rbegin()->second.begin()),
                    bidOrderPriceTable.rbegin()->first);
            return false;
        }
        else if (!bidQuotePriceTable.empty() && order_.orderPrice <= bidQuotePriceTable.rbegin()->first)   // 如果自成交
        {
            sprintf(order_.errorMessage, 
                    "Self Trade:Ask[%d@%d] crossed Quote Bid[%d@%d]", 
                    order_.internalOrderId,
                    order_.orderPrice,
                    *(bidQuotePriceTable.begin()->second.begin()),
                    bidQuotePriceTable.begin()->first);
            return false;
        }
        else
        {
            return true;
        }
        break;
    default:
        sprintf(order_.errorMessage, "No LongShort");
        return false;
    }
}

bool RiskControlModule::selfTradeCheck(Quote & quote_) const noexcept
{
    int instrumentIndex = hashInstrumentId(quote_.instrumentId);
    auto &bidPriceTable = _bidOrderPriceTableByInstrument[instrumentIndex];
    auto &askPriceTable = _askOrderPriceTableByInstrument[instrumentIndex];
    if (quote_.bidOrderPrice >= quote_.askOrderPrice)
    {
        sprintf(quote_.errorMessage, 
                "Self Trade:Bid[%d@%d] crossed Ask[%d@%d]", 
                quote_.bidInternalOrderId,
                quote_.bidOrderPrice,
                quote_.askInternalOrderId,
                quote_.askOrderPrice);
        return false;
    }
    else if (!askPriceTable.empty() && quote_.bidOrderPrice >= askPriceTable.begin()->first)
    {
        sprintf(quote_.errorMessage, 
                "Self Trade:Bid[%d@%d] crossed Order Ask[%d@%d]", 
                quote_.bidInternalOrderId,
                quote_.bidOrderPrice,
                *(askPriceTable.begin()->second.begin()),
                askPriceTable.begin()->first);
        return false;
    }
    else if (!bidPriceTable.empty() && quote_.askOrderPrice <= bidPriceTable.rbegin()->first)
    {
        sprintf(quote_.errorMessage, 
                "Self Trade:Ask[%d@%d] crossed Order Bid[%d@%d]", 
                quote_.askInternalOrderId,
                quote_.askOrderPrice,
                *(bidPriceTable.rbegin()->second.begin()),
                bidPriceTable.rbegin()->first);
        return false;
    }
    else
    {
        return true;
    }
}

bool RiskControlModule::riskControlCheck(Order & order_) const noexcept
{
    int volumeLimit = RiskControllerManager::getInstance().getVolumeLimit(order_.instrumentId);
    int positionLimit = RiskControllerManager::getInstance().getPositionLimit(order_.instrumentId);
    double relativePriceDeviationLimit = RiskControllerManager::getInstance().getRelativePriceLimit(order_.instrumentId);
    int absolutePriceDeviationLimit = RiskControllerManager::getInstance().getAbsolutePriceLimit(order_.instrumentId);
    auto const& instrument = InstrumentManager::getInstance().getInstruments()[hashInstrumentId(order_.instrumentId)];
    int tick = (instrument.minimumTick * instrument.minTickMultiplier + 0.5);
    if (order_.volumeOriginalTotal > volumeLimit)
    {
        sprintf(order_.errorMessage, "Volume limit exceeded, volume %d > %d", order_.volumeOriginalTotal, volumeLimit);
        return false;
    }
    switch(order_.longShort)
    {
    case LONG_:
        if (instrument.totalLongPosition + order_.volumeOriginalTotal > positionLimit)
        {
            sprintf(order_.errorMessage, 
                    "Long Position limit exceeded,position[%d]+volume[%d]>limit[%d]", 
                    instrument.totalLongPosition.load(),
                    order_.volumeOriginalTotal,
                    positionLimit);
            return false;
        }
        if (instrument.ask1VolumeOnMarket != 0 
                && order_.orderPrice > instrument.ask1PriceOnMarket * (1 + relativePriceDeviationLimit)
                && order_.orderPrice > instrument.ask1PriceOnMarket + absolutePriceDeviationLimit * tick)
        {
            sprintf(order_.errorMessage, 
                    "Deviation limit exceeded,bidPrice[%d]>marketAsk[%ld]*(1+deviation[%f])", 
                    order_.orderPrice,
                    instrument.ask1PriceOnMarket.load(),
                    relativePriceDeviationLimit);
            return false;
        }
        break;
    case SHORT_:
        if (instrument.totalShortPosition + order_.volumeOriginalTotal > positionLimit)
        {
            sprintf(order_.errorMessage, 
                    "Short Position limit exceeded,position[%d]+volume[%d]>limit[%d]",
                    instrument.totalShortPosition.load(),
                    order_.volumeOriginalTotal,
                    positionLimit);
            return false;
        }
        if (instrument.bid1VolumeOnMarket != 0 
                && order_.orderPrice * (1 + relativePriceDeviationLimit)< instrument.bid1PriceOnMarket
                && order_.orderPrice < instrument.bid1PriceOnMarket - absolutePriceDeviationLimit * tick)
        {
            sprintf(order_.errorMessage, 
                    "Deviation limit exceeded,askPrice[%d]<marketBid[%ld]/(1+deviation[%f])", 
                    order_.orderPrice,
                    instrument.bid1PriceOnMarket.load(),
                    relativePriceDeviationLimit);
            return false;
        }
        break;
    default:
        sprintf(order_.errorMessage, "No LongShort");
        return false;
    }
    return selfTradeCheck(order_);
}

bool RiskControlModule::riskControlCheck(Quote & quote_) const noexcept
{
    int volumeLimit = RiskControllerManager::getInstance().getVolumeLimit(quote_.instrumentId);
    int positionLimit = RiskControllerManager::getInstance().getPositionLimit(quote_.instrumentId);
    double relativePriceDeviationLimit = RiskControllerManager::getInstance().getRelativePriceLimit(quote_.instrumentId);
    int absolutePriceDeviationLimit = RiskControllerManager::getInstance().getAbsolutePriceLimit(quote_.instrumentId);
    auto const& instrument = InstrumentManager::getInstance().getInstruments()[hashInstrumentId(quote_.instrumentId)];
    int tick = (instrument.minimumTick * instrument.minTickMultiplier + 0.5);
    if (quote_.bidVolumeOriginalTotal > volumeLimit)
    {
        sprintf(quote_.errorMessage, "Bid volume limit exceeded, volume %d > %d", quote_.bidVolumeOriginalTotal, volumeLimit);
        return false;
    }
    if (quote_.askVolumeOriginalTotal > volumeLimit)
    {
        sprintf(quote_.errorMessage, "Aid volume limit exceeded, volume %d > %d", quote_.askVolumeOriginalTotal, volumeLimit);
        return false;
    }
    if (instrument.totalLongPosition + quote_.bidVolumeOriginalTotal > positionLimit)
    {
        sprintf(quote_.errorMessage, 
                "Long Position limit exceeded,position[%d]+volume[%d]>limit[%d]", 
                instrument.totalLongPosition.load(),
                quote_.bidVolumeOriginalTotal,
                positionLimit);
        return false;
    }
    if (instrument.totalShortPosition + quote_.askVolumeOriginalTotal > positionLimit)
    {
        sprintf(quote_.errorMessage, 
                "Short Position limit exceeded,position[%d]+volume[%d]>limit[%d]", 
                instrument.totalShortPosition.load(),
                quote_.askVolumeOriginalTotal,
                positionLimit);
        return false;
    }
    if (instrument.ask1VolumeOnMarket != 0 
            && quote_.bidOrderPrice > instrument.ask1PriceOnMarket * (1 + relativePriceDeviationLimit)
            && quote_.bidOrderPrice > instrument.ask1PriceOnMarket + absolutePriceDeviationLimit * tick)
    {
        sprintf(quote_.errorMessage, 
                "Deviation limit exceeded,bidPrice[%d]>marketAsk[%ld]*(1+deviation[%f])", 
                quote_.bidOrderPrice,
                instrument.ask1PriceOnMarket.load(),
                relativePriceDeviationLimit);
        return false;
    }
    if (instrument.bid1VolumeOnMarket != 0 
            && quote_.askOrderPrice * (1 + relativePriceDeviationLimit)< instrument.bid1PriceOnMarket
            && quote_.askOrderPrice < instrument.bid1PriceOnMarket - absolutePriceDeviationLimit * tick)
    {
        sprintf(quote_.errorMessage, 
                "Deviation limit exceeded,askPrice[%d]<marketBid[%ld]/(1+deviation[%f])", 
                quote_.askOrderPrice,
                instrument.bid1PriceOnMarket.load(),
                relativePriceDeviationLimit);
        return false;
    }
    if (instrument.marketVolume != 0 
            && quote_.bidOrderPrice > instrument.lastPriceOnMarket * (1 + relativePriceDeviationLimit)
            && quote_.bidOrderPrice > instrument.lastPriceOnMarket + absolutePriceDeviationLimit * tick)
    {
        sprintf(quote_.errorMessage, 
                "Deviation limit exceeded,bidPrice[%d]>marketLast[%ld]*(1+deviation[%f])", 
                quote_.bidOrderPrice,
                instrument.lastPriceOnMarket.load(),
                relativePriceDeviationLimit);
        return false;
    }
    if (instrument.marketVolume != 0 
            && quote_.askOrderPrice * (1 + relativePriceDeviationLimit)< instrument.lastPriceOnMarket
            && quote_.askOrderPrice < instrument.lastPriceOnMarket - absolutePriceDeviationLimit * tick)
    {
        sprintf(quote_.errorMessage, 
                "Deviation limit exceeded,askPrice[%d]<marketLast[%ld]/(1+deviation[%f])", 
                quote_.askOrderPrice,
                instrument.lastPriceOnMarket.load(),
                relativePriceDeviationLimit);
        return false;
    }
    return selfTradeCheck(quote_);
}

bool RiskControlModule::riskControlCheck(Exec & exec_) const noexcept
{
	// TODO 异常行弃权控制
	return true;
}

void RiskControlModule::updatePriceTable(Order const& order_)
{
    int instrumentIndex = hashInstrumentId(order_.instrumentId);
    auto &bidPriceTable = _bidOrderPriceTableByInstrument[instrumentIndex];
    auto &askPriceTable = _askOrderPriceTableByInstrument[instrumentIndex];
    switch(order_.longShort)
    {
    case LONG_:
        {
            switch(order_.orderStatus)
            {
            case PENDING_ADD:
                bidPriceTable[order_.orderPrice].insert(order_.internalOrderId);
                break;
            case INSERT_FAILED:
            case DELETED:
            case PARTIAL_DELETED:
            case FILLED:
                {
                    PriceTable::iterator it = bidPriceTable.find(order_.orderPrice);
                    if (it != bidPriceTable.end())
                    {
                        it->second.erase(order_.internalOrderId);
                        if (it->second.empty()) bidPriceTable.erase(it);
                    }
                }
                break;
            default:
                break;
            }
        }
        break;
    case SHORT_:
        {
            switch(order_.orderStatus)
            {
            case PENDING_ADD:
                askPriceTable[order_.orderPrice].insert(order_.internalOrderId);
                break;
            case INSERT_FAILED:
            case DELETED:
            case PARTIAL_DELETED:
            case FILLED:
                {
                    PriceTable::iterator it = askPriceTable.find(order_.orderPrice);
                    if (it != askPriceTable.end())
                    {
                        it->second.erase(order_.internalOrderId);
                        if (it->second.empty()) askPriceTable.erase(it);
                    }
                }
                break;
            default:
                break;
			}
        }
        break;
    default:
        break;
    }
}

void RiskControlModule::updatePriceTable(Quote const& quote_)
{
    int instrumentIndex = hashInstrumentId(quote_.instrumentId);
    PriceTable *pBidPriceTable = nullptr;
    PriceTable *pAskPriceTable = nullptr;
    switch(quote_.exchangeId)
    {
    case SSE:
    case SZSE:
    case CZCE:
    case SHFE:
        pBidPriceTable = &(_bidQuotePriceTableByInstrument[instrumentIndex]);
        pAskPriceTable = &(_askQuotePriceTableByInstrument[instrumentIndex]);
        break;
    case CFFEX:
    case DCE:
        pBidPriceTable = &(_bidOrderPriceTableByInstrument[instrumentIndex]);
        pAskPriceTable = &(_askOrderPriceTableByInstrument[instrumentIndex]);
        break;
    default:
        assert(false);
        break;
    }
    auto &bidPriceTable = *pBidPriceTable;
    auto &askPriceTable = *pAskPriceTable;
    switch(quote_.quoteStatus)
    {
    case PENDING_ADD:
        bidPriceTable[quote_.bidOrderPrice].insert(quote_.bidInternalOrderId);
        askPriceTable[quote_.askOrderPrice].insert(quote_.askInternalOrderId);
        break;
    case INSERT_FAILED:
    case DELETED:
    case PARTIAL_DELETED:
    case FILLED:
        {
            PriceTable::iterator bidIt = bidPriceTable.find(quote_.bidOrderPrice);
            if (bidIt != bidPriceTable.end())
            {
                bidIt->second.erase(quote_.bidInternalOrderId);
                if (bidIt->second.empty()) bidPriceTable.erase(bidIt);
            }
            PriceTable::iterator askIt = askPriceTable.find(quote_.askOrderPrice);
            if (askIt != askPriceTable.end())
            {
                askIt->second.erase(quote_.askInternalOrderId);
                if (askIt->second.empty()) askPriceTable.erase(askIt);
            }
        }
        break;
    default:
        break;
    }
}

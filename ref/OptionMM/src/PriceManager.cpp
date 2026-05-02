#include "PriceManager.h"
#include "Strategy.h"
#include "OptionPricingUtility.h"
#include "log4cplus/logger.h"
#include "log4cplus/loggingmacros.h"
#include "math.h"

using namespace std;

PriceManager& PriceManager::getInstance()
{
    static PriceManager instance;
    return instance;
}

pair<optional<PriceType>, optional<PriceType>> PriceManager::calcPrices(Instrument& instrument, int level_)
{
	int multiplier = instrument.minTickMultiplier;
	int tick = round(instrument.minimumTick * multiplier);
	PriceSuggestor priceSuggestor = instrument.pStrategy[level_]->getPriceSuggestor();
	if (priceSuggestor == MAX_RESPONSIBILITY_SPREAD)
	{
		auto rawPriceSpread = OptionPricingUtility::getMaxSpread(instrument, level_);
		if (!rawPriceSpread.first || !rawPriceSpread.second)
		{
			return { nullopt, nullopt };
		}
		int bidPrice = ceil(*(rawPriceSpread.first) * multiplier);
		int askPrice = floor(*(rawPriceSpread.second) * multiplier);
		return { round((double)bidPrice / tick)*tick, round((double)askPrice / tick)*tick };
	}
	else if (priceSuggestor == FLEXIBLE_RESPONSE)
	{
		auto rawPriceSpread = OptionPricingUtility::getMaxSpread(instrument, level_);
		if (!rawPriceSpread.first || !rawPriceSpread.second)
		{
			return { nullopt, nullopt };
		}
		int bidMaxObligationPrice = ceil(*rawPriceSpread.first * multiplier);
		int askMaxObligationPrice = floor(*rawPriceSpread.second * multiplier);

		auto rawBidTheoPrice = OptionPricingUtility::getTheoreticalBidPrice(instrument, level_);
		auto rawAskTheoPrice = OptionPricingUtility::getTheoreticalAskPrice(instrument, level_);
		if (!rawBidTheoPrice || !rawAskTheoPrice)
		{
			return { nullopt, nullopt };
		}
		int bidTheoPrice = floor(*rawBidTheoPrice * multiplier);
		int askTheoPrice = round(*rawAskTheoPrice * multiplier);

		int bidMarketPrice, askMarketPrice, bidMarketVolume, askMarketVolume;
		if (instrument.bidOffset == 0 && instrument.followMarketDataRefreshFlag == true)
		{
			bidMarketPrice = instrument.bid1PriceOnMarket;
			if (instrument.bidOrderPrice[level_] == bidMarketPrice)
			{
				bidMarketVolume = instrument.bid1VolumeOnMarket - instrument.bidVolume[level_];
			}
			else
			{
				bidMarketVolume = instrument.bid1VolumeOnMarket;
			}
		}
		else
		{
			bidMarketPrice = instrument.bid1PriceOnMarket + instrument.bidOffset;
			bidMarketVolume = instrument.bid1VolumeOnMarket;
		}
		if (instrument.askOffset == 0 && instrument.followMarketDataRefreshFlag == true)
		{
			askMarketPrice = instrument.ask1PriceOnMarket;
			if (instrument.askOrderPrice[level_] == askMarketPrice)
			{
				askMarketVolume = instrument.ask1VolumeOnMarket - instrument.askVolume[level_];
			}
			else
			{
				askMarketVolume = instrument.ask1VolumeOnMarket;
			}
		}
		else
		{
			askMarketPrice = instrument.ask1PriceOnMarket + instrument.askOffset;
			askMarketVolume = instrument.ask1VolumeOnMarket;
		}
		instrument.followMarketDataRefreshFlag = false;

		int bidPrice, askPrice;
		if (bidTheoPrice <= bidMaxObligationPrice)
		{
			bidPrice = bidTheoPrice;
		}
		else
		{
			if (bidMarketVolume <= 0)
			{
				bidPrice = bidMaxObligationPrice;
			}
			else
			{
				if (bidMarketPrice < bidMaxObligationPrice)
				{
					bidPrice = bidMaxObligationPrice;
				}
				else if (bidMarketPrice < bidTheoPrice)
				{
					bidPrice = bidMarketPrice;
				}
				else
				{
					bidPrice = bidTheoPrice;
				}
			}
		}
		if (askTheoPrice >= askMaxObligationPrice)
		{
			askPrice = askTheoPrice;
		}
		else
		{
			if (askMarketVolume <= 0)
			{
				askPrice = askMaxObligationPrice;
			}
			else
			{
				if (askMarketPrice > askMaxObligationPrice)
				{
					askPrice = askMaxObligationPrice;
				}
				else if (askMarketPrice > askTheoPrice)
				{
					askPrice = askMarketPrice;
				}
				else
				{
					askPrice = askTheoPrice;
				}
			}
		}

		//LOG4CPLUS_DEBUG(_logger, "FLEXIBLE_RESPONSE: instrumentId=" << instrument.instrumentId << ", bidMaxObligationPrice=" << bidMaxObligationPrice << ", askMaxObligationPrice=" << askMaxObligationPrice << ", bidTheoPrice=" << bidTheoPrice << ", askTheoPrice=" << askTheoPrice << ", bidMarketPrice=" << bidMarketPrice << ", askMarketPrice=" << askMarketPrice << ", bidPrice=" << bidPrice << ", askPrice=" << askPrice << ", retBid=" << round((double)bidPrice / tick)*tick << ", retAsk=" << round((double)askPrice / tick)*tick);

		return { round((double)bidPrice / tick)*tick, round((double)askPrice / tick)*tick };
	}
	else
	{
		return { calcPrice(instrument, level_, LONG_), calcPrice(instrument, level_, SHORT_) };
	}
}

optional<PriceType> PriceManager::calcPrice(Instrument const& instrument, int level_, LongShort longShort_)
{
    PriceSuggestor priceSuggestor = instrument.pStrategy[level_]->getPriceSuggestor();
    int multiplier = instrument.minTickMultiplier;
	int tick = round(instrument.minimumTick * multiplier);
    optional<PriceType> price;
    switch (priceSuggestor)
    {
    case EXACT_PRICE:
        switch(longShort_)
        {
        case LONG_:
            price = instrument.suggestedBidPrice[level_];
            break;
        case SHORT_:
            price = instrument.suggestedAskPrice[level_];
            break;
        default:
            break;
        }
        break;
    case FOLLOW_THE_MARKET:
        if (longShort_ == LONG_)
        {
			if (instrument.bid1VolumeOnMarket > 0)
			{
				if (instrument.bidSideStatus[level_] == PARTIAL_FILLED || instrument.bidSideStatus[level_] == EXCHANGE_ORDER)
				{
					if (instrument.bidOrderPrice[level_] == instrument.bid1PriceOnMarket && instrument.bidVolume[level_] == instrument.bid1VolumeOnMarket)
					{
						return nullopt;
					}
				}
				price = instrument.bid1PriceOnMarket + instrument.bidOffset;
			}
            else
                return nullopt;
        }
        else
        {
			if (instrument.ask1PriceOnMarket > 0)
			{
				if (instrument.askSideStatus[level_] == PARTIAL_FILLED || instrument.askSideStatus[level_] == EXCHANGE_ORDER)
				{
					if (instrument.askOrderPrice[level_] == instrument.ask1PriceOnMarket && instrument.askVolume[level_] == instrument.ask1VolumeOnMarket)
					{
						return nullopt;
					}
				}
				price = instrument.ask1PriceOnMarket + instrument.askOffset;
			}
            else
                return nullopt;
        }
        break;  
    case THEORETICAL_PRICE_WITH_JOIN:
        if (longShort_ == LONG_) 
        {
            auto doublePrice = OptionPricingUtility::getTheoreticalBidPrice(instrument, level_);
            if (doublePrice) 
            {
                price = floor(*doublePrice * multiplier);
                if (price >= instrument.bid1PriceOnMarket && instrument.bid1VolumeOnMarket != 0) price = instrument.bid1PriceOnMarket;
            }
            else
            {
                return nullopt;
            }
        }
        else
        {
            auto doublePrice = OptionPricingUtility::getTheoreticalAskPrice(instrument, level_);
            if (doublePrice) 
            {
                price = round(*doublePrice * multiplier);
                if (price <= instrument.ask1PriceOnMarket && instrument.ask1VolumeOnMarket != 0) price = instrument.ask1PriceOnMarket;
            }
            else
            {
                return nullopt;
            }
        }
        break;  
    case BLACK_SCHOLES:
        if (longShort_ == LONG_) 
        {
            auto doublePrice = OptionPricingUtility::getTheoreticalBidPrice(instrument, level_);
            if (doublePrice) 
            {
                price = floor(*doublePrice * multiplier);
            }
            else
            {
                return nullopt;
            }
        }
        else
        {
            auto doublePrice = OptionPricingUtility::getTheoreticalAskPrice(instrument, level_);
            if (doublePrice) 
            {
                price = round(*doublePrice * multiplier);
            }
            else
            {
                return nullopt;
            }
        }
        break;  
    case THEORETICAL_PRICE_WITH_DIMING:
        if (longShort_ == LONG_)
        {
            auto doublePrice = OptionPricingUtility::getTheoreticalBidPrice(instrument, level_);
            if (doublePrice) 
            {
                price = floor(*doublePrice * multiplier);
                if (price > instrument.bid1PriceOnMarket) price = instrument.bid1PriceOnMarket + tick;
            }
            else
            {
                return nullopt;
            }
        }
        else
        {
            auto doublePrice = OptionPricingUtility::getTheoreticalAskPrice(instrument, level_);
            if (doublePrice) 
            {
                price = round(*doublePrice * multiplier);
                if (price <= instrument.ask1PriceOnMarket) price = instrument.ask1PriceOnMarket - tick;
            }
            else
            {
                return nullopt;
            }
        }
        break;  
    case THEORETICAL_PRICE_NO_CROSS:
        if (longShort_ == LONG_) 
        {
            auto doublePrice = OptionPricingUtility::getTheoreticalBidPrice(instrument, level_);
            if (doublePrice) 
            {
                price = floor(*doublePrice * multiplier);
                if (price >= instrument.ask1PriceOnMarket && instrument.ask1VolumeOnMarket != 0) price = instrument.ask1PriceOnMarket - tick;
            }
            else
            {
                return nullopt;
            }
        }
        else
        {
            auto doublePrice = OptionPricingUtility::getTheoreticalAskPrice(instrument, level_);
            if (doublePrice) 
            {
                price = round(*doublePrice * multiplier);
                if (price <= instrument.bid1PriceOnMarket && instrument.bid1VolumeOnMarket != 0) price = instrument.bid1PriceOnMarket + tick;
            }
            else
            {
                return nullopt;
            }
        }
        break;
	case MAX_RESPONSIBILITY_SPREAD:
		if (longShort_ == LONG_)
		{
			if (strcmp(instrument.underlyingId, "510050") == 0 || strcmp(instrument.underlyingId, "IO") == 0)
			{
				price = getMaxObligationBid(instrument);
			}
		}
		else
		{
			if (strcmp(instrument.underlyingId, "510050") == 0 || strcmp(instrument.underlyingId, "IO") == 0)
			{
				price = getMaxObligationAsk(instrument);
			}
		}
	break;
    default:
        LOG4CPLUS_ERROR(_logger, "无法识别PriceSuggestor(" << priceSuggestor << ")！");
        break;  
    }
	if (price)
	{
		price = round((double)*price / tick)*tick;
	}
	else
	{
		return nullopt;
	}
    switch(longShort_)
    {
        case LONG_:
			if (instrument.upperLimit != 0)
			{
				return min<int>(*price, instrument.upperLimit);
			}
			else
			{
				return nullopt;
			}
        case SHORT_:
			if (instrument.lowerLimit != 0)
			{
				return max<int>(*price, instrument.lowerLimit);
			}
			else
			{
				return nullopt;
			}
        case LONG_SHORT_UNINITIALIZED:
            return nullopt;
    }
    return nullopt;
}

// 检查发单价格是否合法
// 检查自成交
// 此函数不抛异常，异常由日志记录，同时返回false
// 此处逻辑/判断条件须根据具体合约设计
CheckPriceResult PriceManager::checkPrice(int price_, int instrumentIndex_, LongShort longShort_)
{
    return OK;
}

bool PriceManager::needChange(Instrument const& instrument_, int level_, LongShort longShort_)
{
    auto& instrument = instrument_;
    auto suggestedBid = instrument_.suggestedBidPrice[level_];
    auto suggestedAsk = instrument_.suggestedAskPrice[level_];
    int price_ = 0;
    int oldPrice_ = 0;
    switch(longShort_)
    {
        case LONG_:
            if (!suggestedBid) return true;
            oldPrice_ = instrument.bidOrderPrice[level_];
            price_ = *suggestedBid;
            if (price_ < instrument.lowerLimit && oldPrice_ < instrument.lowerLimit)
            {
                return false;
            }
            else if (instrument.bidVolume[level_] < instrument.minVolume)
            {
                return true;
            }
            break;
        case SHORT_:
            if (!suggestedAsk) return true;
            oldPrice_ = instrument.askOrderPrice[level_];
            price_ = *suggestedAsk;
            if (price_ > instrument.upperLimit && oldPrice_ > instrument.upperLimit)
            {
                return false;
            }
            else if (instrument.askVolume[level_] < instrument.minVolume)
            {
                return true;
            }
            break;
        default:
            return true;
    }
    if (price_ == oldPrice_)
        return false;
    int sensitivity = instrument.sensitivity[level_];
    PriceType spread = max<PriceType>(suggestedAsk.value_or(0) - suggestedBid.value_or(0), 1);
    if (abs(price_- oldPrice_) * 1000 > spread * sensitivity)
    {
        return true;
    }
    else
    {
        return false;
    }
}

int PriceManager::getMaxObligationBid(Instrument const& instrument_)
{
    int midPrice = OptionPricingUtility::getTheoreticalPrice(instrument_) * instrument_.minTickMultiplier;
    if (strcmp(instrument_.underlyingId, "510050") == 0)
    {
        if (instrument_.daysToExpiry < 63)
        {
            if (midPrice > 262) return ceil(midPrice / 1.05);
            else return midPrice - 12;
        }
        else
        {
            if (midPrice > 275) return ceil(midPrice / 1.1);
            else return midPrice - 12;
        }
    }
    else if (strcmp(instrument_.underlyingId, "IO") == 0)
    {
        if (instrument_.daysToExpiry < 28)
        {
            if (midPrice < 53)
                return midPrice - 1;
            else if (midPrice < 107)
                return midPrice - 2;
            else if (midPrice < 263)
                return midPrice - 6;
            else if (midPrice < 520)
                return midPrice - 12;
            else if (midPrice < 1288)
                return midPrice - 20;
            else if (midPrice < 2575)
                return midPrice - 37;
            else if (midPrice < 5150)
                return midPrice - 75;
            else if (midPrice < 10300)
                return midPrice - 150;
            else
                return midPrice - 300;
        }
        else
        {
            if (midPrice < 55)
                return midPrice - 2;
            else if (midPrice < 110)
                return midPrice - 5;
            else if (midPrice < 270)
                return midPrice - 10;
            else if (midPrice < 538)
                return midPrice - 20;
            else if (midPrice < 1313)
                return midPrice - 37;
            else if (midPrice < 2625)
                return midPrice - 62;
            else if (midPrice < 5250)
                return midPrice - 125;
            else if (midPrice < 10500)
                return midPrice - 250;
            else
                return midPrice - 500;
        }
    }
    return 0;
}
int PriceManager::getMaxObligationAsk(Instrument const& instrument_)
{
    int midPrice = OptionPricingUtility::getTheoreticalPrice(instrument_) * instrument_.minTickMultiplier;
    if (strcmp(instrument_.underlyingId, "510050") == 0)
    {
        if (instrument_.daysToExpiry < 63)
        {
            if (midPrice > 262) return floor(midPrice * 1.047);
            else return midPrice + 12;
        }
        else
        {
            if (midPrice > 275) return floor(midPrice * 1.09);
            else return midPrice + 12;
        }
    }
    else if (strcmp(instrument_.underlyingId, "IO") == 0)
    {
        if (instrument_.daysToExpiry < 28)
        {
            if (midPrice < 53)
                return midPrice + 1;
            else if (midPrice < 107)
                return midPrice + 2;
            else if (midPrice < 263)
                return midPrice + 6;
            else if (midPrice < 520)
                return midPrice + 12;
            else if (midPrice < 1288)
                return midPrice + 20;
            else if (midPrice < 2575)
                return midPrice + 37;
            else if (midPrice < 5150)
                return midPrice + 75;
            else if (midPrice < 10300)
                return midPrice + 150;
            else
                return midPrice + 300;
        }
        else
        {
            if (midPrice < 55)
                return midPrice + 2;
            else if (midPrice < 110)
                return midPrice + 5;
            else if (midPrice < 270)
                return midPrice + 10;
            else if (midPrice < 538)
                return midPrice + 20;
            else if (midPrice < 1313)
                return midPrice + 37;
            else if (midPrice < 2625)
                return midPrice + 62;
            else if (midPrice < 5250)
                return midPrice + 125;
            else if (midPrice < 10500)
                return midPrice + 250;
            else
                return midPrice + 500;
        }
    }
    return numeric_limits<int>::max();
}
PriceManager::PriceManager()
{
    _logger = log4cplus::Logger::getInstance( stringToTString("PriceManager"));
}

PriceManager::~PriceManager()
{
}


#pragma once

#include <map>
#include <set>
#include <vector>
#include <atomic>

#include "datatypes.h"
#include "MessageSubscriber.h"

enum class ConsolidatorType : unsigned char
{
    NoConsolidator,
    OptionSynthetic,
};

class IInstrumentConsolidator
{
public:
    using BidPriceBook = std::map<PriceType, VolumeType, std::greater<PriceType>>;
    using AskPriceBook = std::map<PriceType, VolumeType, std::less<PriceType>>;
    struct PriceBook
    {
        InstrumentIdType instrumentId;
        BidPriceBook bid;
        AskPriceBook ask;
    };
    using PriceBookSubscriber = MessageSubscriber<PriceBook>*;

    virtual ConsolidatorType getType() const = 0;
    virtual BidPriceBook getBidPriceBook() const = 0;
    virtual AskPriceBook getAskPriceBook() const = 0;
    virtual int getBestBidPrice() const = 0;
    virtual int getBestAskPrice() const = 0;
    virtual int getBestBidVolume() const = 0;
    virtual int getBestAskVolume() const = 0;
    virtual std::pair<int, int> getManipulatedBidInfo() const = 0;
    virtual std::pair<int, int> getManipulatedAskInfo() const = 0;
    virtual void addInstrument(std::string instrumentId_) = 0;
    virtual void setChildInstrumentIds(std::vector<std::string> instrumentIds_) = 0;
    virtual bool linkChildInstruments() = 0;
    virtual std::vector<std::string> getChildInstrumentIds() const = 0;
    virtual void rebuildPriceBook() = 0;
    virtual void subscribePriceBook(PriceBookSubscriber subscriber_) = 0;
    virtual void unsubscribePriceBook(PriceBookSubscriber subscriber_) = 0;
};


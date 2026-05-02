/*************************************************************************
    > File Name: d/SVN/SVN/Dev/OptionMM/OptionMarketMakerSystem/OptionMarketMakerSystem/PostTradeService.h
    > Author: Zhu Liang
    > Mail: zhuliang@csc.com.cn 
    > Created Time: 2017年09月 8日 16:22:25
 ************************************************************************/
#pragma once

#include<iostream>
#include <vector>
#include <iterator>
#include <future>
#include <atomic>
#include <memory>
#include "ommglobals.h"
#include "LockFreeMPMCQueue.h"
#include "MessagingService.h"
#include "ITradeListener.h"


class PostTradeService : public ITradeListener
{
public:
    static PostTradeService& getInstance();

    /* FUN: 完成相关成员变量初始化操作
     *
     *  IN: 
     * OUT: 是否初始化成功
     */
    bool initialize();

    void start();
    void stop();

    /* FUN: 处理行权，该函数负责将处理结果通过MessagingService返给调用端
     *      函数主要通过插入Fake Trade来实现行权
     *
     *  IN: underlyingPriceOnExpiation_合约到期时标的价格
     * OUT: 
     */
    void processOptionExercise(int underlyingPriceOnExpiation_);

    /* FUN: 处理PnL Reset，该函数负责将处理结果通过MessagingService返给调用端
     *      该函数将更新数据库合约表(with dateTime)
     *
     *  IN: dateTime_：Reset时的日期时间: yymmddhhMMss
     * OUT: 
     */
    void processPnLReset(long dateTime_);

    /* FUN: 处理情景分析，该函数负责将处理结果通过MessagingService返给调用端
     *      函数输出到Excel文件
     *
     *  IN: basePrice_：标的价格，volatility_：波动率
     * OUT: 
     */
    void processRunScenario(int basePrice_, int volatility_);

    void onTrade(Trade const& trade_) override;
    void run();

    // 单例实现规范
    void operator=(PostTradeService const& ) = delete;
    PostTradeService(PostTradeService const& ) = delete;

private:
    PostTradeService();
    virtual ~PostTradeService();
    bool toMapMessage(Trade const& trade_, std::unique_ptr<MapMessage> &message_);
    void publish(Trade const& trade_);
    void handleQueryAllTradesRequest(MapMessage const* message_);
    void onMessage(Message const* message_);
    void setupMessageProcessor();

    std::unordered_map<uint64_t, Trade> _trades;
    LockFreeMPMCQueue<Trade> _tradesQueue{MAX_QUEUE_LENGTH};

    std::atomic<bool> _isRunning;
    std::future<void> _future;
    std::unique_ptr<cms::Session> _session;
    std::unique_ptr<cms::Destination> _destinationS2C;
    std::unique_ptr<cms::Destination> _destinationC2S;
    std::unique_ptr<cms::MessageProducer> _producer;
    std::unique_ptr<cms::MessageConsumer> _consumer;

    log4cplus::Logger _logger;
};


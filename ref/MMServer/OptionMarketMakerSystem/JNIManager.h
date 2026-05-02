#pragma once

//#include <jni.h>
#include<iostream>
#include <vector>
#include <iterator>
#include "ommglobals.h"
#ifndef USE_LINUX
    #include "Windows.h"
#endif
#include "functions.h"
#include "log4cplus/logger.h"
#include "log4cplus/loggingmacros.h"

using namespace std;

/*
 * TODO: 记日志；用configuration；异常处理。
 */
class JNIManager
{
public:
    static JNIManager& getInstance()
    {
        static JNIManager instance;
        return instance;
    }

    // 此函数不抛异常，异常由日志记录
    static void logError(JNIEnv* env, jthrowable ex);

    // 允许抛异常，由外层startListeningTradesOrders函数处理
    // 只被startListeningTradesOrders函数调用
    jint initialize(const string& classPath_ = "./RootnetOrdersTradesListener.jar");

    // 允许抛异常，由外层startListeningTradesOrders函数处理
    // 只被startListeningTradesOrders函数调用
    jint registerCallback();

    // 允许抛异常，由外层startListeningTradesOrders函数处理
    // 只被startListeningTradesOrders函数调用
    jint startJava();

    // 此函数不抛异常
    // 此函数主要用于生成tradeId
    int getToday()
    {
        return _today;
    }

    // 单例实现规范
    void operator=(JNIManager const& ) = delete;
    JNIManager(JNIManager const& ) = delete;

private:
    JNIManager();
    virtual ~JNIManager();

    int _today;

    JNIEnv *_env;
    JavaVM *_jvm;
};

struct TradeInformation
{
    int volumeTraded = 0;
    int volumeDeleted = 0;
    std::set<int64_t> tradeIds;
};

// 此函数不抛异常，异常由日志记录
// 这函数的签名很特别，主要是要忽略this指针
void onOrderTrade(JNIEnv* e, jobject, jobject obj);

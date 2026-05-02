#ifndef USE_LINUX
#include "stdafx.h"
#include "Windows.h"
#else
#include <unistd.h>
#endif
#include <jni.h>
#include<iostream>
#include <vector>
#include <iterator>
#include "ommglobals.h"
#include "functions.h"
#include "log4cplus/logger.h"
#include "log4cplus/loggingmacros.h"
#include "JNIManager.h"
#include "RootnetService.h"
#include "OrderService.h"
#include "QuoteService.h"
#include "InstrumentManager.h"
#include <ctime>
#include <atomic>
#include <mutex>
#include <tuple>

using namespace std;


/*
 * TODO: 记日志；用configuration；异常处理。
 */

// 此函数不抛异常，异常由日志记录
void JNIManager::logError(JNIEnv* env, jthrowable ex)
{
    static jclass exClass = nullptr;
    static jmethodID methodID = nullptr;
    try
    {
        if (exClass == nullptr)
        {
            auto exTempClass  = env->FindClass("java/lang/Throwable");
            if(env -> ExceptionCheck() == JNI_TRUE || exTempClass == nullptr)
            {
                env -> ExceptionClear();
                LOG4CPLUS_ERROR(jniLogger, "logError函数无法获得本地异常类！");
                return;
            }
            exClass = (jclass)env->NewGlobalRef(exTempClass);
            env->DeleteLocalRef(exTempClass);
            if(env -> ExceptionCheck() == JNI_TRUE || exClass == nullptr)
            {
                env -> ExceptionClear();
                LOG4CPLUS_ERROR(jniLogger, "logError函数无法获得全局异常类！");
                exClass = nullptr;
                return;
            }
        }
        if (methodID == nullptr)
        {
            methodID = env->GetMethodID(exClass, "toString", "()Ljava/lang/String;");
            if(env -> ExceptionCheck() == JNI_TRUE || methodID == nullptr)
            {
                env -> ExceptionClear();
                LOG4CPLUS_ERROR(jniLogger, "logError函数无法获得异常类toString函数！");
                return;
            }
        }
        jstring message = (jstring)env->CallObjectMethod(ex, methodID);
        char errorMessage[1024];
        int strlen_ = (int)env->GetStringUTFLength(message);
        env->GetStringUTFRegion(message, 0, strlen_ > 1024? 1023 : strlen_, errorMessage);
        if(env -> ExceptionCheck() == JNI_TRUE)
        {
            env -> ExceptionClear();
            LOG4CPLUS_ERROR(jniLogger, "logError函数无法获得传入参数异常的错误信息！");
            return;
        }
        errorMessage[1023] = '\0';
        LOG4CPLUS_ERROR(jniLogger, "logError:" << errorMessage);
    }
    catch(std::exception const& e)
    {
         LOG4CPLUS_ERROR(jniLogger, "logError函数出错！原因：" << e.what());
    }
    catch(...)
    {
        LOG4CPLUS_ERROR(jniLogger, "logError函数出错！原因未知！");
    }
}

// 允许抛异常，由外层startListeningTradesOrders函数处理
// 只被startListeningTradesOrders函数调用
jint JNIManager::initialize(const string& classPath_)
{
    // 先初始化时间
    time_t theTime = time(nullptr);
    tm aTime;
    localtime_r(&theTime, &aTime);
    _today = aTime.tm_mday + aTime.tm_mon * 100 + aTime.tm_year * 10000;

    vector<string> opts;  
    /*支持远程调试*/
    /*
    string dbg0 = "-X";
    dbg0 = dbg0 + "debug";
    opts.push_back(dbg0);
    string dbg1 = "-X";
    dbg1 = dbg1 + "runjdwp:t" + "ransport=dt_socket,server=y,suspend=n,address=10225";
    opts.push_back(dbg1);
    */
    /*支持远程调试*/

    opts.push_back("-Xmx128m");
    opts.push_back("-Xmn64m");
    opts.push_back("-Xss512k");
    opts.push_back("-Djava.compiler=NONE");
    opts.push_back("-Djava.class.path=" + classPath_);
    opts.push_back("-verbose:jni");

    JavaVMInitArgs vm_args;
    JavaVMOption* options = new JavaVMOption[opts.size()];
    for (unsigned int i = 0; i < opts.size(); ++i)
    {
        options[i].optionString = (char*) opts[i].c_str();
    }
    vm_args.version = JNI_VERSION_1_6;
    vm_args.options = options;
    vm_args.nOptions = (jint)opts.size();
    vm_args.ignoreUnrecognized = JNI_TRUE;
    jint rc = JNI_CreateJavaVM(&_jvm, (void**)&_env, &vm_args);
    delete options;
    return rc;
}

// 允许抛异常，由外层startListeningTradesOrders函数处理
// 只被startListeningTradesOrders函数调用
jint JNIManager::registerCallback()
{
    ccharpc nameOfMethod = "onOrderTrade";
    ccharpc parameters = "(Lcom/rootnet/client/api/subscript/value/TradingResultValue;)V";
    char methodName[CHAR_SMALL_SIZE];
    char parameterString[CHAR_MEDIAN_SIZE];
    STRCPY(methodName, nameOfMethod);
    STRCPY(parameterString, parameters);
    JNINativeMethod methods[] { { methodName, parameterString, (void *)&onOrderTrade } };
    //JNINativeMethod methods[] { { "onOrderTrade", "(Lcom/rootnet/client/api/subscript/value/TradingResultValue;)V", (void *)&onOrderTrade } };

    if (_env == nullptr)
    {
        LOG4CPLUS_ERROR(jniLogger, "JVM还未初始化！");
        return JNI_ERR;
    }

    jclass cls2 = _env->FindClass("com/csc/orderstradeslistener/TradingResultValueEventHandler");
    if(_env -> ExceptionCheck() == JNI_TRUE || cls2 == nullptr)
    {
        auto ex = _env->ExceptionOccurred();
        LOG4CPLUS_ERROR(jniLogger, "无法找到RootnetOrdersTradesListener!");
        _env -> ExceptionClear();
        if (ex == nullptr) LOG4CPLUS_ERROR(jniLogger, "具体原因未知！"); else logError(_env, ex);
        return JNI_ERR;
    }  

    // JNI Documents:
    // Returns “0” on success; returns a negative value on failure.
    jint rc = _env->RegisterNatives(cls2, methods, 1);
    if(_env -> ExceptionCheck() == JNI_TRUE || rc != 0)
    {
        auto ex = _env->ExceptionOccurred();
        LOG4CPLUS_ERROR(jniLogger, "无法注册回调函数！");
        _env -> ExceptionClear();
        if (ex == nullptr) LOG4CPLUS_ERROR(jniLogger, "具体原因未知！"); else logError(_env, ex);
    }
    return rc;
}

// 允许抛异常，由外层startListeningTradesOrders函数处理
// 只被startListeningTradesOrders函数调用
jint JNIManager::startJava()
{
    if (_env == nullptr)
    {
        LOG4CPLUS_ERROR(jniLogger, "JVM还未初始化！");
        return JNI_ERR;
    }
    jclass mainclass = _env ->FindClass("com/csc/orderstradeslistener/StartListener");
    if(_env -> ExceptionCheck() == JNI_TRUE || mainclass == nullptr)
    {
        auto ex = _env->ExceptionOccurred();
        LOG4CPLUS_ERROR(jniLogger, "无法找到StartListener!");
        _env -> ExceptionClear();
        if (ex == nullptr) LOG4CPLUS_ERROR(jniLogger, "具体原因未知！"); else logError(_env, ex);
        return JNI_ERR;
    }

    jmethodID methedID = _env ->GetStaticMethodID(mainclass, "main", "([Ljava/lang/String;)V");
    if(_env -> ExceptionCheck() == JNI_TRUE || methedID == nullptr)
    {
        auto ex = _env->ExceptionOccurred();
        LOG4CPLUS_ERROR(jniLogger, "无法找到main函数!");
        _env -> ExceptionClear();
        if (ex == nullptr) LOG4CPLUS_ERROR(jniLogger, "具体原因未知！"); else logError(_env, ex);
        return JNI_ERR; 
    }
    LOG4CPLUS_INFO(jniLogger, "开始启动OrdersTradesListener...");
    _env ->CallStaticVoidMethod(mainclass, methedID, nullptr);
    if(_env -> ExceptionCheck() == JNI_TRUE)
    {
        auto ex = _env->ExceptionOccurred();
        LOG4CPLUS_ERROR(jniLogger, "无法启动OrdersTradesListener!");
        _env -> ExceptionClear();
        if (ex == nullptr) LOG4CPLUS_ERROR(jniLogger, "具体原因未知！"); else logError(_env, ex);
        return JNI_ERR; 
    }

    LOG4CPLUS_INFO(jniLogger, "OrdersTradesListener启动完成！");
    return JNI_OK;
}

JNIManager::JNIManager()
    : _today(-1)
{
}

JNIManager::~JNIManager()
{
    _jvm->DestroyJavaVM();
}

// 此函数不抛异常，异常由日志记录
// 这函数的签名很特别，主要是要忽略this指针
// 由于Java库中在收回报时用了Disruptor库(LockFree Queue)，故这里可能有多线程调用
void onOrderTrade(JNIEnv* e, jobject, jobject obj)
{
    static std::atomic<uint64_t> uniqueTradeIdForToday(0);
    static std::unordered_map<std::string, TradeInformation> tradeInformationMap; 
    static std::mutex tradeInfoMutex;

    //回报类型
    static jmethodID getReturnType = e->GetMethodID(e->GetObjectClass(obj), "getReturnType", "()I");
    //市场代码
    static jmethodID getExchId = e->GetMethodID(e->GetObjectClass(obj), "getExchId", "()Ljava/lang/String;");
    //流水号，根网内部成交编号
    //static jmethodID getSerialNum = e->GetMethodID(e->GetObjectClass(obj), "getSerialNum", "()I");
    //证券代码
    static jmethodID getStkId = e->GetMethodID(e->GetObjectClass(obj), "getStkId", "()Ljava/lang/String;");
    //委托数量
    static jmethodID getOrderQty = e->GetMethodID(e->GetObjectClass(obj), "getOrderQty", "()I");
    //委托价格
    static jmethodID getOrderPrice = e->GetMethodID(e->GetObjectClass(obj), "getOrderPrice", "()D");
    //合同序号
    static jmethodID getCNum = e->GetMethodID(e->GetObjectClass(obj), "getContractNum", "()Ljava/lang/String;");
    //成交数量
    static jmethodID getKnokQty = e->GetMethodID(e->GetObjectClass(obj), "getKnockQty", "()I");
    //成交价格
    static jmethodID getKnockPrice = e->GetMethodID(e->GetObjectClass(obj), "getKnockPrice", "()D");
    //成交时间
    static jmethodID getKnockTime = e->GetMethodID(e->GetObjectClass(obj), "getKnockTime", "()Ljava/lang/String;");
    //成交编号
    static jmethodID getKnockCode = e->GetMethodID(e->GetObjectClass(obj), "getKnockCode", "()Ljava/lang/String;");
    //交易所错误编码
    //static jmethodID getExchErrorCode = e->GetMethodID(e->GetObjectClass(obj), "getExchErrorCode", "()Ljava/lang/String;");
    //交易所错误编码描述
    static jmethodID getMemo = e->GetMethodID(e->GetObjectClass(obj), "getMemo", "()Ljava/lang/String;");
    //客户资金账号
    //static jmethodID getAcctId = e->GetMethodID(e->GetObjectClass(obj), "getAcctId", "()Ljava/lang/String;");
    //市场股东代码
    //static jmethodID getRegId = e->GetMethodID(e->GetObjectClass(obj), "getRegId", "()Ljava/lang/String;");
    //开平标记
    static jmethodID getF_offsetFlag = e->GetMethodID(e->GetObjectClass(obj), "getF_offSetFlag", "()Ljava/lang/String;");
    // 买卖标志
    static jmethodID getBsFlag = e->GetMethodID(e->GetObjectClass(obj), "getBsFlag", "()Ljava/lang/String;");
    // 现货买卖标志
    static jmethodID getOrderType = e->GetMethodID(e->GetObjectClass(obj), "getOrderType", "()Ljava/lang/String;");
    // 累计成交数量
    static jmethodID getTotalKnokQty = e->GetMethodID(e->GetObjectClass(obj), "getTotalKnockQty", "()J");

    static jmethodID getOrderSource = e->GetMethodID(e->GetObjectClass(obj), "getOrderSource", "()I");
    /*
    //以下输出参数名
    jmethodID mid = e->GetMethodID(e->GetObjectClass(obj), "getClass", "()Ljava/lang/Class;");
    jobject clsObj = e->CallObjectMethod(obj, mid);
    mid = e->GetMethodID(e->GetObjectClass(clsObj), "getName", "()Ljava/lang/String;");
    jstring strObj = (jstring)e->CallObjectMethod(clsObj, mid);
    const char* str = e->GetStringUTFChars(strObj, NULL);
    printf("\nCalling class is: %s\n", str);
    e->ReleaseStringUTFChars(strObj, str);
    */

    try
    {
        if(e -> ExceptionCheck() == JNI_TRUE)
        {
            auto ex = e->ExceptionOccurred();
            LOG4CPLUS_ERROR(jniLogger, "回报函数收到错误，很可能是之前调用导致的异常！");
            e -> ExceptionClear();
            if (ex == nullptr) LOG4CPLUS_ERROR(jniLogger, "具体原因未知！"); else JNIManager::logError(e, ex);
            return;
        }

        Order orderResponse;

        //auto returnType = (OrderReturnType)((jint)e->CallObjectMethod(obj, getReturnType));
        auto returnType = (OrderReturnType)(e->CallIntMethod(obj, getReturnType));
        if(e -> ExceptionCheck() == JNI_TRUE)
        {
            auto ex = e->ExceptionOccurred();
            LOG4CPLUS_ERROR(jniLogger, "回报函数无法得到根网ReturnType！");
            e -> ExceptionClear();
            if (ex == nullptr) LOG4CPLUS_ERROR(jniLogger, "具体原因未知！"); else JNIManager::logError(e, ex);
            return;
        }
        //orderResponse.returnType = returnType;

        char str[CHAR_MEDIAN_SIZE] = {};
        char memoString[CHAR_MEDIAN_SIZE] = {};
        jint stringLength;

        jstring exchangeId = (jstring)e->CallObjectMethod(obj, getExchId);
        stringLength = e->GetStringUTFLength(exchangeId);
        e->GetStringUTFRegion(exchangeId, 0, stringLength, str);
        if(e -> ExceptionCheck() == JNI_TRUE)
        {
            auto ex = e->ExceptionOccurred();
            LOG4CPLUS_ERROR(jniLogger, "回报函数无法得到ExchangeId！" << orderResponse);
            e -> ExceptionClear();
            if (ex == nullptr) LOG4CPLUS_ERROR(jniLogger, "具体原因未知！"); else JNIManager::logError(e, ex);
            return;
        }
        orderResponse.exchangeId = translateRootnetExchangeId(str);

        jstring stkId = (jstring)e->CallObjectMethod(obj, getStkId);
        if (stkId != nullptr)
        {
            stringLength = e->GetStringUTFLength(stkId);
            e->GetStringUTFRegion(stkId, 0, stringLength, str);
            if(e -> ExceptionCheck() == JNI_TRUE)
            {
                auto ex = e->ExceptionOccurred();
                LOG4CPLUS_ERROR(jniLogger, "回报函数无法得到StkId！" << orderResponse);
                e -> ExceptionClear();
                if (ex == nullptr) LOG4CPLUS_ERROR(jniLogger, "具体原因未知！"); else JNIManager::logError(e, ex);
                return;
            }
            orderResponse.instrumentId = str;
        }
        else
        {
            LOG4CPLUS_ERROR(jniLogger, "回报函数无法得到StkId！" << orderResponse);
            return;
        }

        Instrument* instruments = InstrumentManager::getInstance().getInstruments();
        int instrumentIndex = hashInstrumentId(orderResponse.instrumentId);
        if (instrumentIndex < 0)
        {
            LOG4CPLUS_ERROR(jniLogger, "无法Dehash委托回报中的instrumentId!" << orderResponse);
            return;
        }

        jstring cNum = (jstring)e->CallObjectMethod(obj, getCNum);
        if (cNum != nullptr)
        {
            stringLength = e->GetStringUTFLength(cNum);
            e->GetStringUTFRegion(cNum, 0, stringLength, str);
            if(e -> ExceptionCheck() == JNI_TRUE)
            {
                auto ex = e->ExceptionOccurred();
                LOG4CPLUS_ERROR(jniLogger, "回报函数无法得到根网报单号！" << orderResponse);
                e -> ExceptionClear();
                if (ex == nullptr) LOG4CPLUS_ERROR(jniLogger, "具体原因未知！"); else JNIManager::logError(e, ex);
                return;
            }
            strcpy(orderResponse.orderId, str);
        }
        else
        {
            LOG4CPLUS_ERROR(jniLogger, "回报函数无法得到根网报单号！" << orderResponse);
            return;
        }


        char rawKnockCode[32] = {};
        jstring knockCodeStr = (jstring)e->CallObjectMethod(obj, getKnockCode);
        int64_t knockCode = -1;
        if (knockCodeStr != nullptr)
        {
            stringLength = e->GetStringUTFLength(knockCodeStr);
            e->GetStringUTFRegion(knockCodeStr, 0, stringLength, str);
            if(e -> ExceptionCheck() == JNI_TRUE)
            {
                auto ex = e->ExceptionOccurred();
                LOG4CPLUS_ERROR(jniLogger, "回报函数无法得到根网报单号！" << orderResponse);
                e -> ExceptionClear();
                if (ex == nullptr) LOG4CPLUS_ERROR(jniLogger, "具体原因未知！"); else JNIManager::logError(e, ex);
            }
            strcpy(rawKnockCode, str);
            knockCode = atoi(str);
        }

        jstring bsFlag = (jstring)e->CallObjectMethod(obj, getBsFlag);
        if (bsFlag != nullptr)
        {
            stringLength = e->GetStringUTFLength(bsFlag);
            e->GetStringUTFRegion(bsFlag, 0, stringLength, str);
            if(e -> ExceptionCheck() == JNI_TRUE)
            {
                auto ex = e->ExceptionOccurred();
                LOG4CPLUS_ERROR(jniLogger, "回报函数无法得到BSFlag！" << orderResponse);
                e -> ExceptionClear();
                if (ex == nullptr) LOG4CPLUS_ERROR(jniLogger, "具体原因未知！"); else JNIManager::logError(e, ex);
                return;
            }
            switch(str[0])
            {
                case 'B':
                case 'b':
                    orderResponse.longShort = LONG_;
                    break;
                case 'S':
                case 's':
                    orderResponse.longShort = SHORT_;
                    break;
                default:
                    LOG4CPLUS_ERROR(jniLogger, "No Side Info:" << orderResponse);
                    break;
            }
        }

        jstring orderType = (jstring)e->CallObjectMethod(obj, getOrderType);
        if (orderType != nullptr)
        {
            stringLength = e->GetStringUTFLength(orderType);
            e->GetStringUTFRegion(orderType, 0, stringLength, str);
            if(e -> ExceptionCheck() == JNI_TRUE)
            {
                auto ex = e->ExceptionOccurred();
                LOG4CPLUS_ERROR(jniLogger, "回报函数无法得到OrderType！" << orderResponse);
                e -> ExceptionClear();
                if (ex == nullptr) LOG4CPLUS_ERROR(jniLogger, "具体原因未知！"); else JNIManager::logError(e, ex);
                return;
            }
            switch(str[0])
            {
                case 'B':
                case 'b':
                    orderResponse.longShort = LONG_;
                    break;
                case 'S':
                case 's':
                    orderResponse.longShort = SHORT_;
                    break;
                default:
                    LOG4CPLUS_ERROR(jniLogger, "No Side Info:" << orderResponse);
                    break;
            }
        }

        jstring offsetFlag = (jstring)e->CallObjectMethod(obj, getF_offsetFlag);
        if (offsetFlag != nullptr)
        {
            stringLength = e->GetStringUTFLength(offsetFlag);
            e->GetStringUTFRegion(offsetFlag, 0, stringLength, str);
            if(e -> ExceptionCheck() == JNI_TRUE)
            {
                auto ex = e->ExceptionOccurred();
                LOG4CPLUS_ERROR(jniLogger, "回报函数无法得到OffsetFlag！" << orderResponse);
                e -> ExceptionClear();
                if (ex == nullptr) LOG4CPLUS_ERROR(jniLogger, "具体原因未知！"); else JNIManager::logError(e, ex);
                return;
            }
            orderResponse.openClose = (str[0] == 'O' || str[0] == 'o')? OPEN : CLOSE;
        }

        int knokQty = (int)e->CallIntMethod(obj, getKnokQty);
        if(e -> ExceptionCheck() == JNI_TRUE)
        {
            auto ex = e->ExceptionOccurred();
            LOG4CPLUS_ERROR(jniLogger, "回报函数无法得到KnokQty！" << orderResponse);
            e -> ExceptionClear();
            if (ex == nullptr) LOG4CPLUS_ERROR(jniLogger, "具体原因未知！"); else JNIManager::logError(e, ex);
            return;
        }

        long totalKnokQty = (long)e->CallLongMethod(obj, getTotalKnokQty);
        if(e -> ExceptionCheck() == JNI_TRUE)
        {
            auto ex = e->ExceptionOccurred();
            LOG4CPLUS_ERROR(jniLogger, "回报函数无法得到TotalKnokQty！" << orderResponse);
            e -> ExceptionClear();
            if (ex == nullptr) LOG4CPLUS_ERROR(jniLogger, "具体原因未知！"); else JNIManager::logError(e, ex);
            return;
        }
        orderResponse.volumeTraded = totalKnokQty;

        int multiplier = instruments[instrumentIndex].minTickMultiplier;
        //orderResponse.tradedPrice = (int)(totalKnockAmount / totalKnokQty * multiplier + 0.5);

        int orderQty = (int)e->CallIntMethod(obj, getOrderQty);
        if(e -> ExceptionCheck() == JNI_TRUE)
        {
            auto ex = e->ExceptionOccurred();
            LOG4CPLUS_ERROR(jniLogger, "回报函数无法得到orderQty！" << orderResponse);
            e -> ExceptionClear();
            if (ex == nullptr) LOG4CPLUS_ERROR(jniLogger, "具体原因未知！"); else JNIManager::logError(e, ex);
            return;
        }
        orderResponse.volumeOriginalTotal = orderQty;
        orderResponse.volumeTotal = orderQty - totalKnokQty;

        int orderSource = (int)e->CallIntMethod(obj, getOrderSource);
        if(e -> ExceptionCheck() == JNI_TRUE)
        {
            auto ex = e->ExceptionOccurred();
            LOG4CPLUS_ERROR(jniLogger, "回报函数无法得到orderSource！" << orderResponse);
            e -> ExceptionClear();
            if (ex == nullptr) LOG4CPLUS_ERROR(jniLogger, "具体原因未知！"); else JNIManager::logError(e, ex);
            return;
        }

        double orderPrice = (double)e->CallDoubleMethod(obj, getOrderPrice);
        if(e -> ExceptionCheck() == JNI_TRUE)
        {
            auto ex = e->ExceptionOccurred();
            LOG4CPLUS_ERROR(jniLogger, "回报函数无法得到orderPrice！" << orderResponse);
            e -> ExceptionClear();
            if (ex == nullptr) LOG4CPLUS_ERROR(jniLogger, "具体原因未知！"); else JNIManager::logError(e, ex);
            return;
        }
        orderResponse.orderPrice = (int)(orderPrice * multiplier + 0.5);


        jstring memo = (jstring)e->CallObjectMethod(obj, getMemo);
        if (memo != nullptr)
        {
            jstringToChar(e, memo, memoString);
            //stringLength = e->GetStringUTFLength(memo);
            //e->GetStringUTFRegion(memo, 0, stringLength, memoString);
            if(e -> ExceptionCheck() == JNI_TRUE)
            {
                auto ex = e->ExceptionOccurred();
                LOG4CPLUS_ERROR(jniLogger, "回报函数无法得到memo！" << orderResponse);
                e -> ExceptionClear();
                if (ex == nullptr) LOG4CPLUS_ERROR(jniLogger, "具体原因未知！"); else JNIManager::logError(e, ex);
                return;
            }
            STRCPY(orderResponse.errorMessage, memoString);
        }
        else
        {
            STRCPY(orderResponse.errorMessage, "");
        }


        jstring knokTime = (jstring)e->CallObjectMethod(obj, getKnockTime );
        if (knokTime != nullptr)
        {
            stringLength = e->GetStringUTFLength(knokTime);
            e->GetStringUTFRegion(knokTime, 0, stringLength, str);
            if(e -> ExceptionCheck() == JNI_TRUE)
            {
                auto ex = e->ExceptionOccurred();
                LOG4CPLUS_ERROR(jniLogger, "回报函数无法得到KnokTime！" << orderResponse);
                e -> ExceptionClear();
                if (ex == nullptr) LOG4CPLUS_ERROR(jniLogger, "具体原因未知！"); else JNIManager::logError(e, ex);
                return;
            }
            orderResponse.lastTradedTime = atoll(str);
        }
        else
        {
            orderResponse.lastTradedTime = -1;
        }

        std::unique_lock<mutex> lck(tradeInfoMutex);
        auto& tradeInfo = tradeInformationMap[orderResponse.orderId];
        lck.unlock();

        bool isTrade = false;
        switch(returnType)
        {
            case RETURN_TYPE_CONFIRM:   //委托确认成功
                orderResponse.orderStatus = EXCHANGE_ORDER;
                break;
            case RETURN_TYPE_CONFIRM_INVALID:   //委托确认非法
                orderResponse.orderStatus = INSERT_FAILED;
                break;
            case RETURN_TYPE_KNOCK:    //成交
                assert(knockCode != -1);
                lck.lock();
                if (auto [it, isInserted] = tradeInfo.tradeIds.insert(knockCode); isInserted)
                {
                    assert(*it == knockCode);
                    tradeInfo.volumeTraded += knokQty;
                    orderResponse.volumeTraded = tradeInfo.volumeTraded;
                    orderResponse.volumeTotal = orderResponse.volumeOriginalTotal - tradeInfo.volumeTraded - tradeInfo.volumeDeleted;
                }
                else
                {
                    LOG4CPLUS_WARN(jniLogger, "Multiplie OrderFeed with Knock Code[" << knockCode << "]");
                }
                lck.unlock();
                if (orderResponse.volumeTraded == orderResponse.volumeOriginalTotal)
                {
                    orderResponse.orderStatus = FILLED;
                }
                else
                {
                    orderResponse.orderStatus = PARTIAL_FILLED;
                }
                isTrade = true;
                break;
            case RETURN_TYPE_WITHDRAW_EXCHANGE: //交易所撤单成功
                assert(knockCode != -1);
                lck.lock();
                if (auto [it, isInserted] = tradeInfo.tradeIds.insert(knockCode); isInserted)
                {
                    assert(*it == knockCode);
                    tradeInfo.volumeDeleted += knokQty;
                    orderResponse.volumeTotal = 0;
                    orderResponse.volumeTraded = orderResponse.volumeOriginalTotal - orderResponse.volumeTotal - tradeInfo.volumeDeleted;
                }
                else
                {
                    LOG4CPLUS_WARN(jniLogger, "Multiplie OrderFeed with Knock Code[" << knockCode << "]");
                }
                lck.unlock();
                if (orderResponse.volumeTraded != 0)
                {
                    orderResponse.orderStatus = PARTIAL_DELETED;
                }
                else
                {
                    orderResponse.orderStatus = DELETED;
                }
                break;
            case RETURN_TYPE_WITHDRAW_INTERNAL: //根网系统内部撤单成功
                orderResponse.orderStatus = DELETED;
                break;
            case RETURN_TYPE_WITHDRAW_REJECT:   //交易所撤单非法
                orderResponse.orderStatus = DELETE_FAILED;
                break;
            default:
                LOG4CPLUS_ERROR(jniLogger, "无法识别ReturnType=" << returnType << " " << orderResponse);
                return;
        }
        if (isTrade)
        {
            double tradedPrice = (double)e->CallDoubleMethod(obj, getKnockPrice);
            if(e -> ExceptionCheck() == JNI_TRUE)
            {
                auto ex = e->ExceptionOccurred();
                LOG4CPLUS_ERROR(jniLogger, "回报函数无法得到tradedPrice！" << orderResponse);
                e -> ExceptionClear();
                if (ex == nullptr) LOG4CPLUS_ERROR(jniLogger, "具体原因未知！"); else JNIManager::logError(e, ex);
                return;
            }
            Trade trade;
            trade.instrumentId = orderResponse.instrumentId;
            trade.tradeId = orderResponse.lastTradedTime * 1000 + ((uniqueTradeIdForToday++) % 1000);
            strcpy(trade.orderId, orderResponse.orderId);
            trade.longShort = orderResponse.longShort;
            trade.openClose = orderResponse.openClose;
            trade.volumeTraded = knokQty;
            //trade.volumeOriginalTotal = orderResponse.volumeOriginalTotal;
            trade.tradedPrice = (int)(tradedPrice * multiplier + 0.5);
            trade.tradeTime = orderResponse.lastTradedTime;
            trade.platformId = ROOTNET;
            trade.isDeleted = false;
            trade.exchangeId = orderResponse.exchangeId;
            STRCPY(trade.comments, orderResponse.errorMessage);

            if (orderSource != 502 && orderSource != 503)
            {
                OrderService::getInstance().pushTrade(trade);
            }
            else
            {
                QuoteService::getInstance().pushTrade(trade);
            }

        }
        orderResponse.platformId = ROOTNET;
        if (orderSource != 502 && orderSource != 503)
        {
            OrderService::getInstance().pushOrder(orderResponse);
        }
        else
        {
            QuoteService::getInstance().pushOrder(orderResponse);
        }
    }
    catch(std::exception const& e)
    {
         LOG4CPLUS_ERROR(jniLogger, "回报处理函数出错！原因：" << e.what());
    }
    catch(...)
    {
        LOG4CPLUS_ERROR(jniLogger, "回报处理函数出错！原因未知！");
    }
}

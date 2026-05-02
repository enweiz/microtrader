// depthmduserapi.h : depthmduserapi DLL 的主头文件
//

#pragma once

enum CallBackType        
{
	cbt_unknow = 0,		        // 未知回报
	cbt_OnUserLogin,            // 消息通知
	cbt_OnRspSubMarketData,     // 订阅行情回报
	cbf_OnRtnDepthMarketData    // 行情回报
};

typedef void (*FCallBackFunc)(int, void *, void *, int, bool);

extern "C" _declspec(dllexport) int CreateDepthMdApi(
	const char* userid, const char* userpsw, FCallBackFunc pCallBackFunc);

extern "C" _declspec(dllexport) int SubscribeMarketData(char* instIdList);

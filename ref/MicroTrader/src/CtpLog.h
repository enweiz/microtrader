//////////////////////////////////////////////////////////////////////////
///CtpLog.h
//////////////////////////////////////////////////////////////////////////
#ifndef __CTPLOG_H__
#define __CTPLOG_H__

#include "Thread.h"
#include <string>
#include <mutex>
#include <condition_variable>

// log节点
struct LogMsgNode
{
	string logmsg;
	int fileid;
	unsigned int logtime;
	LogMsgNode * Next;
};

class CtpLog : public Thread
{
public:
	CtpLog();
	~CtpLog();

	void AddLogMsg(string logmsg, int fileid);
	virtual void Execute();
protected:
	void Initialize();
private:
	mutex	     m_LogMutex;
	condition_variable	m_LogCond;
	bool 		 m_HaveData;
	LogMsgNode * m_FirstNode;				// 行情队列首节点
	LogMsgNode * m_LastNode;				// 行情队列末节点
};

#endif
#include "CtpLog.h"
#include "Common.h"
#include <fstream>

CtpLog::CtpLog()
{
	m_FirstNode = NULL;    // 消息队列首节点
	m_LastNode = NULL;     // 消息队列末节点
}

CtpLog::~CtpLog()
{
	m_HaveData = false;//删除临界区
}

void CtpLog::AddLogMsg(string logmsg, int fileid)
{
	LogMsgNode * pNode = new LogMsgNode;

	pNode->Next = NULL;
	pNode->logmsg = GetNowTime() + logmsg;
	pNode->fileid = fileid;
	pNode->logtime = timeGetTime();

	unique_lock<mutex> locker(m_LogMutex);
	if (m_LastNode)
		m_LastNode->Next = pNode;
	else
		m_FirstNode = pNode;
	m_LastNode = pNode;
	m_HaveData = true;
	m_LogCond.notify_one();
}

void CtpLog::Execute()
{
	Initialize();
	while (m_Status == RUNNING)
	{
		LogMsgNode * workNode = NULL;
		LogMsgNode * nextNode = NULL;
		{
			unique_lock<mutex>locker(m_LogMutex);
			workNode = m_FirstNode;
			m_FirstNode = NULL;
			m_LastNode = NULL;
			m_LogCond.wait(locker, [this]() {
				return m_HaveData;
			});
			m_HaveData = false;//取出数据
		}

		if (workNode)
		{
			// 记录日志
			char strlogtime[20] = { 0 };
			while (workNode)
			{
				ofstream fout;
				char filename[100];
				snprintf(filename, sizeof(filename), "TradingLog/%s/log%d.csv", g_TradingDay, workNode->fileid);
				fout.open(filename, ios_base::app);

				snprintf(strlogtime, sizeof(strlogtime), "%u", workNode->logtime);

				fout << strlogtime << "," << workNode->logmsg << endl;

				fout.flush();
				fout.close();

				nextNode = workNode->Next;
				delete workNode;
				workNode = nextNode;
			}

		}
		Sleep(2000);
	}
}

void CtpLog::Initialize()
{
	while (strlen(g_TradingDay) != 8)
		Sleep(1000);

	char Directory[100];
	snprintf(Directory, sizeof(Directory), "TradingLog/%s", g_TradingDay);

	CheckExistDirectory(Directory);
}


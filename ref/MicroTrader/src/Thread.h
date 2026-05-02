#pragma once
#include <thread>

using namespace std;

class Thread
{
public:
	enum ThreadStatus
	{
		READY,		// 当前线程处于准备状态
		RUNNING,	// 处于运行状态
		EXITING,	// 线程正在退出
		EXIT,		// 已经退出 
	};
public:
	Thread();
	virtual ~Thread();
public:
	void Start();
	virtual void Execute() = 0;
	ThreadStatus GetStatus() { return m_Status; }
	void SetStatus(ThreadStatus status) { m_Status = status; }

protected:
	thread TaskThread;
	ThreadStatus m_Status;
};


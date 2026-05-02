#include "Thread.h"

void ThreadProcess(void * AThread)
{
	Thread * thread = (Thread *)AThread;
	if (thread == NULL)return;
	thread->SetStatus(Thread::RUNNING);
	thread->Execute();
	thread->SetStatus(Thread::EXIT);
	return;
}

Thread::Thread()
{
	m_Status = Thread::READY;
}

Thread::~Thread()
{
	m_Status = ThreadStatus::EXITING;
	TaskThread.~thread();
}
void Thread::Start() {
	if (m_Status != Thread::READY)return;
	TaskThread = thread(std::bind(ThreadProcess, this));
	TaskThread.detach();
}

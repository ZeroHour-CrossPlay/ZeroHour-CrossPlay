/* SPDX-License-Identifier: GPL-3.0-or-later */
// Threads end by themselves when they are stopped.
#include <gtest/gtest.h>

#include "WWLib/always.h"
#include "WWLib/thread.h"

#include <atomic>

namespace
{

class TestThread : public ThreadClass
{
public:
	explicit TestThread(unsigned msToFinish = 0) : m_msToFinish(msToFinish) {}
	virtual ~TestThread() override { Stop(); }

	std::atomic<int> m_started{0};
	std::atomic<int> m_finished{0};

protected:
	virtual void Thread_Function() override
	{
		++m_started;
		while (running)
			Switch_Thread();
		Sleep_Ms(m_msToFinish);
		++m_finished;
	}

private:
	const unsigned m_msToFinish;
};

void waitUntilStarted(const TestThread &thread)
{
	while (thread.m_started == 0)
		ThreadClass::Sleep_Ms(1);
}

} // namespace

// On a busy PC the thread needed more than 3 seconds, was killed with the heap locked, and the game never closed.
TEST(ThreadTest, StopWaitsForASlowThread)
{
	TestThread thread(3500);
	thread.Execute();
	waitUntilStarted(thread);
	thread.Stop();
	EXPECT_EQ(thread.m_finished, 1);
	EXPECT_FALSE(thread.Is_Running());
}

TEST(ThreadTest, StopRightAfterTheStart)
{
	for (int i = 0; i < 500; ++i)
	{
		TestThread thread;
		thread.Execute();
		thread.Stop();
		ASSERT_EQ(thread.m_finished, thread.m_started);
		ASSERT_FALSE(thread.Is_Running());
	}
}

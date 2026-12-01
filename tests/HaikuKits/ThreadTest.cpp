/*
 * Copyright 2026, Beezer contributors.
 * Distributed under the terms of the MIT License.
 */

// Haiku's threads and teams on Linux (src/build/libroot/thread.cpp).

#include <OS.h>

#include <gtest/gtest.h>

#include <atomic>
#include <csignal>
#include <spawn.h>
#include <sys/types.h>
#include <unistd.h>


extern char** environ;


namespace {


std::atomic<int> sCalls;


status_t
Count(void* data)
{
	sCalls++;
	return *static_cast<int*>(data);
}


status_t
Sleep(void*)
{
	snooze(50000);
	return B_OK;
}


TEST(Thread, StartsSuspendedAndReturnsItsResult)
{
	sCalls = 0;
	int result = 42;
	const thread_id thread = spawn_thread(Count, "counter", B_NORMAL_PRIORITY, &result);
	ASSERT_GT(thread, 0);

	snooze(20000);
	EXPECT_EQ(sCalls, 0) << "a spawned thread waits for resume_thread()";
	thread_info info;
	ASSERT_EQ(get_thread_info(thread, &info), B_OK);
	EXPECT_EQ(info.state, B_THREAD_SUSPENDED);
	EXPECT_STREQ(info.name, "counter");
	EXPECT_EQ(find_thread("counter"), thread);

	ASSERT_EQ(resume_thread(thread), B_OK);
	status_t exitValue = B_ERROR;
	ASSERT_EQ(wait_for_thread(thread, &exitValue), B_OK);
	EXPECT_EQ(exitValue, 42);
	EXPECT_EQ(sCalls, 1);

	EXPECT_EQ(get_thread_info(thread, &info), B_BAD_THREAD_ID);
	EXPECT_EQ(resume_thread(thread), B_BAD_THREAD_ID);
}


TEST(Thread, WaitResumesASuspendedThread)
{
	int result = 7;
	const thread_id thread = spawn_thread(Count, "waited", B_LOW_PRIORITY, &result);
	status_t exitValue = B_ERROR;
	ASSERT_EQ(wait_for_thread(thread, &exitValue), B_OK);
	EXPECT_EQ(exitValue, 7);
}


TEST(Thread, RunningThreadsCannotBeStoppedFromOutside)
{
	const thread_id thread = spawn_thread(Sleep, "sleeper", B_NORMAL_PRIORITY, nullptr);
	ASSERT_EQ(resume_thread(thread), B_OK);
	EXPECT_EQ(resume_thread(thread), B_BAD_THREAD_STATE);
	EXPECT_EQ(suspend_thread(thread), B_NOT_ALLOWED);
	EXPECT_EQ(kill_thread(thread), B_NOT_ALLOWED);
	EXPECT_EQ(send_signal(thread, 0), B_OK);
	EXPECT_EQ(wait_for_thread(thread, nullptr), B_OK);
}


TEST(Thread, OwnIdIsStable)
{
	const thread_id self = find_thread(nullptr);
	EXPECT_GT(self, 0);
	EXPECT_EQ(find_thread(nullptr), self);
	EXPECT_EQ(wait_for_thread(self, nullptr), B_BAD_THREAD_ID);
	EXPECT_EQ(find_thread("no such thread"), B_NAME_NOT_FOUND);
	EXPECT_EQ(spawn_thread(nullptr, "none", B_NORMAL_PRIORITY, nullptr), B_BAD_VALUE);
}


pid_t
Spawn(const char* command)
{
	pid_t pid = -1;
	const char* argv[] = {"/bin/sh", "-c", command, nullptr};
	if (posix_spawn(&pid, "/bin/sh", nullptr, nullptr, const_cast<char**>(argv), environ) != 0)
		return -1;
	return pid;
}


TEST(Team, WaitReturnsTheExitStatus)
{
	const pid_t team = Spawn("exit 3");
	ASSERT_GT(team, 0);
	EXPECT_EQ(resume_thread(team), B_OK);
	status_t exitValue = B_ERROR;
	ASSERT_EQ(wait_for_thread(team, &exitValue), B_OK);
	EXPECT_EQ(exitValue, 3);
	EXPECT_EQ(wait_for_thread(team, &exitValue), B_BAD_THREAD_ID);
}


TEST(Team, IsKilledAndSignalled)
{
	const pid_t team = Spawn("sleep 10");
	ASSERT_GT(team, 0);
	thread_info info;
	ASSERT_EQ(get_thread_info(team, &info), B_OK);
	EXPECT_EQ(info.team, team);

	ASSERT_EQ(send_signal(team, SIGTERM), B_OK);
	status_t exitValue = B_OK;
	ASSERT_EQ(wait_for_thread(team, &exitValue), B_OK);
	EXPECT_EQ(exitValue, B_INTERRUPTED);

	const pid_t other = Spawn("sleep 10");
	ASSERT_EQ(kill_thread(other), B_OK);
	ASSERT_EQ(wait_for_thread(other, &exitValue), B_OK);
	EXPECT_EQ(exitValue, B_INTERRUPTED);
}


TEST(System, KnowsItsMemory)
{
	system_info info;
	ASSERT_EQ(get_system_info(&info), B_OK);
	EXPECT_GT(info.max_pages, 0u);
	EXPECT_LE(info.used_pages, info.max_pages);
	EXPECT_GE(info.cpu_count, 1u);
}


} // namespace

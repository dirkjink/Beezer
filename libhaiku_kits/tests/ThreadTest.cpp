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
	// What is tested: spawn_thread() of the Linux port, get_thread_info(), find_thread() by name,
	//   resume_thread() and wait_for_thread().
	// Success criteria: The thread does not run before resume_thread() (no call after 20 ms, state
	//   B_THREAD_SUSPENDED, name "counter", found by name); after resuming, the wait returns its
	//   result 42 and it ran once; afterwards info and resume give B_BAD_THREAD_ID.
	// Why it matters: Beezer's windows start their workers (extracting, adding, splitting, joining)
	//   as on Haiku: spawn, then resume; a thread running too early could read data not set up yet,
	//   and a lost exit value would hide a failed operation.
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
	// What is tested: wait_for_thread() on a thread that was spawned but never resumed.
	// Success criteria: The wait returns B_OK with the thread's result 7.
	// Why it matters: Haiku's wait_for_thread() resumes a suspended thread and code ported from
	//   Haiku relies on it; without that the wait would block forever and hang the window.
	int result = 7;
	const thread_id thread = spawn_thread(Count, "waited", B_LOW_PRIORITY, &result);
	status_t exitValue = B_ERROR;
	ASSERT_EQ(wait_for_thread(thread, &exitValue), B_OK);
	EXPECT_EQ(exitValue, 7);
}


TEST(Thread, RunningThreadsCannotBeStoppedFromOutside)
{
	// What is tested: resume_thread(), suspend_thread(), kill_thread() and send_signal() on a
	//   running thread of the port.
	// Success criteria: Resuming again gives B_BAD_THREAD_STATE, suspending and killing give
	//   B_NOT_ALLOWED, a signal 0 is accepted (B_OK), and the thread still ends normally for
	//   wait_for_thread().
	// Why it matters: Unlike Haiku, POSIX threads cannot be suspended or killed from outside; the
	//   port must say so with an error instead of pretending or taking the process down, so that
	//   Beezer's workers stop by themselves (the cancel flag of the archivers).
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
	// What is tested: find_thread(nullptr) for the calling thread, and the error cases of
	//   find_thread(), wait_for_thread() and spawn_thread().
	// Success criteria: The own id is positive and the same twice; waiting for oneself gives
	//   B_BAD_THREAD_ID; an unknown name gives B_NAME_NOT_FOUND; spawning without a function gives
	//   B_BAD_VALUE.
	// Why it matters: Code ported from Haiku uses its own thread id to know where it runs; an
	//   unstable id would break those checks, and waiting for oneself must fail instead of
	//   deadlocking.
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
	// What is tested: A child process (/bin/sh -c "exit 3") as a team: resume_thread() and
	//   wait_for_thread() on its process id.
	// Success criteria: Resuming the team succeeds; the wait returns B_OK with the exit status 3; a
	//   second wait gives B_BAD_THREAD_ID.
	// Why it matters: The archivers run the system's archive programs (zip, tar, 7z ...) as teams
	//   and judge them by their exit status, as on Haiku; a wrong status would report a failed
	//   operation as done or the other way round.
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
	// What is tested: get_thread_info() of a team, send_signal(SIGTERM) and kill_thread() on child
	//   processes running "sleep 10".
	// Success criteria: The info names the team itself; after SIGTERM and after kill_thread() the
	//   wait returns B_OK with the exit value B_INTERRUPTED.
	// Why it matters: Cancelling an operation sends SIGTERM to the running archive program
	//   (Archiver.cpp); if the signal or the wait failed, a cancelled extraction would go on and
	//   Beezer would wait for it.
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
	// What is tested: get_system_info() of the port.
	// Success criteria: max_pages is above 0, used_pages at most max_pages, and cpu_count at least
	//   1.
	// Why it matters: Beezer sizes its copy buffers (FSUtils, the file joiner) by the system's
	//   memory; zero or inconsistent values would give empty or oversized buffers.
	system_info info;
	ASSERT_EQ(get_system_info(&info), B_OK);
	EXPECT_GT(info.max_pages, 0u);
	EXPECT_LE(info.used_pages, info.max_pages);
	EXPECT_GE(info.cpu_count, 1u);
}


} // namespace

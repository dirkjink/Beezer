/*
 * Copyright 2026, Beezer contributors.
 * Distributed under the terms of the MIT License.
 */

/*!	Beezer: Haiku's threads and teams on Linux. Haiku's version for its build
	tools has only stubs here (one thread, no teams); Beezer runs its
	archivers in threads and the archive programs as processes, and its code
	handles both through Haiku's API.

	Threads are std::threads. As in Haiku, spawn_thread() creates them
	suspended: they start with resume_thread(), or with wait_for_thread(),
	which resumes a thread that waits to be started. A thread that was
	running cannot be suspended or killed (std::thread has no way to), so
	suspend_thread() and kill_thread() refuse threads.

	Teams are the processes Beezer starts (PipeMgr): their id is the process
	id, which on Linux is below 2^22, so the ids of threads start above it.
	wait_for_thread() waits for a team's process and returns its exit
	status, resume_thread()/suspend_thread() continue and stop it,
	kill_thread() and kill_team() kill it, send_signal() signals it.
*/


#include <BeOSBuildCompatibility.h>

#include <OS.h>

#include <signal.h>
#include <string.h>
#include <sys/sysinfo.h>
#include <sys/wait.h>
#include <unistd.h>

#include <condition_variable>
#include <deque>
#include <map>
#include <memory>
#include <mutex>
#include <thread>


namespace {


//! Above every Linux process id (pid_max is at most 2^22).
constexpr thread_id kFirstThreadID = 0x40000000;

//! How many finished threads keep their exit status for wait_for_thread().
constexpr size_t kMaxFinishedThreads = 1024;


struct Thread {
	enum State {
		kSuspended,
		kRunning,
		kFinished
	};

	thread_id			id;
	char				name[B_OS_NAME_LENGTH];
	int32				priority;
	thread_func			function;
	void*				data;
	State				state = kSuspended;
	status_t			result = B_OK;
	std::condition_variable	changed;
};


std::mutex sLock;
std::map<thread_id, std::shared_ptr<Thread>> sThreads;
std::deque<thread_id> sFinished;
thread_id sNextID = kFirstThreadID;

thread_local thread_id tCurrentID = -1;


bool
is_team(thread_id id)
{
	return id > 0 && id < kFirstThreadID;
}


thread_id
allocate_id()
{
	// called with sLock held
	thread_id id = sNextID++;
	if (sNextID < kFirstThreadID)
		sNextID = kFirstThreadID;
	return id;
}


std::shared_ptr<Thread>
find(thread_id id)
{
	// called with sLock held
	auto found = sThreads.find(id);
	return found != sThreads.end() ? found->second : nullptr;
}


void
run(std::shared_ptr<Thread> thread)
{
	tCurrentID = thread->id;
	{
		std::unique_lock<std::mutex> locker(sLock);
		thread->changed.wait(locker,
			[&]() { return thread->state != Thread::kSuspended; });
	}

	const status_t result = thread->function(thread->data);

	std::lock_guard<std::mutex> locker(sLock);
	thread->result = result;
	thread->state = Thread::kFinished;
	thread->changed.notify_all();
	sFinished.push_back(thread->id);
	while (sFinished.size() > kMaxFinishedThreads) {
		sThreads.erase(sFinished.front());
		sFinished.pop_front();
	}
}


status_t
error_from_errno()
{
	return errno == ESRCH || errno == ECHILD ? B_BAD_THREAD_ID : errno;
}


} // namespace


thread_id
spawn_thread(thread_func function, const char* name, int32 priority,
	void* data)
{
	if (function == NULL)
		return B_BAD_VALUE;

	auto thread = std::make_shared<Thread>();
	thread->function = function;
	thread->data = data;
	thread->priority = priority;
	strlcpy(thread->name, name != NULL ? name : "unnamed thread",
		sizeof(thread->name));
	{
		std::lock_guard<std::mutex> locker(sLock);
		thread->id = allocate_id();
		sThreads[thread->id] = thread;
	}

	try {
		std::thread(run, thread).detach();
	} catch (...) {
		std::lock_guard<std::mutex> locker(sLock);
		sThreads.erase(thread->id);
		return B_NO_MORE_THREADS;
	}
	return thread->id;
}


status_t
resume_thread(thread_id id)
{
	if (is_team(id))
		return kill(id, SIGCONT) == 0 ? B_OK : error_from_errno();

	std::lock_guard<std::mutex> locker(sLock);
	std::shared_ptr<Thread> thread = find(id);
	if (thread == nullptr || thread->state == Thread::kFinished)
		return B_BAD_THREAD_ID;
	if (thread->state != Thread::kSuspended)
		return B_BAD_THREAD_STATE;
	thread->state = Thread::kRunning;
	thread->changed.notify_all();
	return B_OK;
}


status_t
suspend_thread(thread_id id)
{
	if (is_team(id))
		return kill(id, SIGSTOP) == 0 ? B_OK : error_from_errno();

	std::lock_guard<std::mutex> locker(sLock);
	if (find(id) == nullptr)
		return B_BAD_THREAD_ID;
	return B_NOT_ALLOWED;
}


status_t
kill_thread(thread_id id)
{
	if (is_team(id))
		return kill_team(id);

	std::lock_guard<std::mutex> locker(sLock);
	if (find(id) == nullptr)
		return B_BAD_THREAD_ID;
	return B_NOT_ALLOWED;
}


status_t
kill_team(team_id team)
{
	if (!is_team(team))
		return B_BAD_TEAM_ID;
	return kill(team, SIGKILL) == 0 ? B_OK : error_from_errno();
}


int
send_signal(pid_t id, unsigned int signal)
{
	if (is_team(id))
		return kill(id, signal) == 0 ? B_OK : error_from_errno();

	std::lock_guard<std::mutex> locker(sLock);
	std::shared_ptr<Thread> thread = find(id);
	if (thread == nullptr || thread->state == Thread::kFinished)
		return B_BAD_THREAD_ID;
	// signal 0 asks whether the thread exists; others cannot be sent to a
	// std::thread
	return signal == 0 ? B_OK : B_NOT_ALLOWED;
}


status_t
wait_for_thread(thread_id id, status_t* returnValue)
{
	if (is_team(id)) {
		int status;
		pid_t result;
		do {
			result = waitpid(id, &status, 0);
		} while (result < 0 && errno == EINTR);
		if (result < 0)
			return error_from_errno();
		if (returnValue != NULL)
			*returnValue = WIFEXITED(status) ? WEXITSTATUS(status) : B_INTERRUPTED;
		return B_OK;
	}

	if (id == find_thread(NULL))
		return B_BAD_THREAD_ID;

	std::unique_lock<std::mutex> locker(sLock);
	std::shared_ptr<Thread> thread = find(id);
	if (thread == nullptr)
		return B_BAD_THREAD_ID;
	if (thread->state == Thread::kSuspended) {
		thread->state = Thread::kRunning;
		thread->changed.notify_all();
	}
	thread->changed.wait(locker,
		[&]() { return thread->state == Thread::kFinished; });
	if (returnValue != NULL)
		*returnValue = thread->result;
	return B_OK;
}


thread_id
find_thread(const char* name)
{
	std::lock_guard<std::mutex> locker(sLock);
	if (name == NULL) {
		// threads Beezer did not spawn (the main thread, NewGUI's windows)
		// get an id when they first ask
		if (tCurrentID < 0)
			tCurrentID = allocate_id();
		return tCurrentID;
	}

	for (const auto& [id, thread] : sThreads) {
		if (thread->state != Thread::kFinished && strcmp(thread->name, name) == 0)
			return id;
	}
	return B_NAME_NOT_FOUND;
}


status_t
rename_thread(thread_id id, const char* name)
{
	if (name == NULL)
		return B_BAD_VALUE;
	std::lock_guard<std::mutex> locker(sLock);
	std::shared_ptr<Thread> thread = find(id);
	if (thread == nullptr)
		return B_BAD_THREAD_ID;
	strlcpy(thread->name, name, sizeof(thread->name));
	return B_OK;
}


status_t
set_thread_priority(thread_id id, int32 priority)
{
	// Linux threads of a normal user share one priority; it is kept for
	// get_thread_info() only
	std::lock_guard<std::mutex> locker(sLock);
	std::shared_ptr<Thread> thread = find(id);
	if (thread == nullptr)
		return B_BAD_THREAD_ID;
	const int32 old = thread->priority;
	thread->priority = priority;
	return old;
}


status_t
_get_thread_info(thread_id id, thread_info* info, size_t size)
{
	if (info == NULL || size != sizeof(thread_info))
		return B_BAD_VALUE;
	memset(info, 0, sizeof(*info));

	if (is_team(id)) {
		if (kill(id, 0) != 0)
			return B_BAD_THREAD_ID;
		info->thread = id;
		info->team = id;
		info->state = B_THREAD_RUNNING;
		info->priority = B_NORMAL_PRIORITY;
		return B_OK;
	}

	std::lock_guard<std::mutex> locker(sLock);
	std::shared_ptr<Thread> thread = find(id);
	if (thread == nullptr || thread->state == Thread::kFinished)
		return B_BAD_THREAD_ID;
	info->thread = id;
	info->team = getpid();
	strlcpy(info->name, thread->name, sizeof(info->name));
	info->state = thread->state == Thread::kSuspended
		? B_THREAD_SUSPENDED : B_THREAD_RUNNING;
	info->priority = thread->priority;
	return B_OK;
}


status_t
get_system_info(system_info* info)
{
	if (info == NULL)
		return B_BAD_VALUE;
	memset(info, 0, sizeof(*info));

	struct sysinfo memory;
	if (sysinfo(&memory) != 0)
		return errno;
	const uint64 unit = memory.mem_unit != 0 ? memory.mem_unit : 1;
	info->max_pages = memory.totalram * unit / B_PAGE_SIZE;
	info->used_pages = (memory.totalram - memory.freeram) * unit / B_PAGE_SIZE;
	const long cpus = sysconf(_SC_NPROCESSORS_ONLN);
	info->cpu_count = cpus > 0 ? (uint32)cpus : 1;
	return B_OK;
}

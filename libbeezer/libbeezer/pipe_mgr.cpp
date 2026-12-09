/*
 * Copyright (c) 2009, Ramshankar (aka Teknomancer)
 * All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted provided that the following conditions are met:
 *
 * -> Redistributions of source code must retain the above copyright notice,
 * this list of conditions and the following disclaimer.
 * -> Redistributions in binary form must reproduce the above copyright notice,
 *    this list of conditions and the following disclaimer in the documentation
 *    and/or other materials provided with the distribution.
 * -> Neither the name of the author nor the names of its contributors may
 *    be used to endorse or promote products derived from this software without
 *    specific prior written permission.
 *
 * THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS"
 * AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE
 * IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE
 * ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDER OR CONTRIBUTORS BE
 * LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR
 * CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF
 * SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS
 * INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN
 * CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE)
 * ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE
 * POSSIBILITY OF SUCH DAMAGE.
 */

#include <libbeezer/pipe_mgr.hpp>

#include <Errors.h>
#include <OS.h>
#include <String.h>
#include <SupportDefs.h>

#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

#include <fcntl.h>
#include <spawn.h>
#include <string.h>  // NOLINT(modernize-deprecated-headers): POSIX's strdup()
#include <unistd.h>

namespace beezer {

// NewGUI port: the archive programs are started with posix_spawnp() instead
// of Haiku's load_image(). Haiku's version pointed this process' stdout and
// stderr at the pipes for the moment of load_image(), which other threads
// would see as well; here only the child gets the pipes (and /dev/null as
// stdin, so that no program waits for an answer), and the working directory
// is set for the child alone (set_working_directory(), where the archivers
// called chdir() for the whole process). The thread_id returned is the
// child's process id, a team for resume_thread() and wait_for_thread() (see
// HaikuKits' thread.cpp); the child runs at once, resume_thread() is
// harmless.

PipeMgr::PipeMgr() = default;

PipeMgr::~PipeMgr() { flush_args(); }

void PipeMgr::flush_args() {
  const int32 count = arg_list_.CountItems();
  for (int32 i = 0; i < count; i++) {
    free(arg_list_.RemoveItem((int32)0));
  }

  arg_list_.MakeEmpty();
  working_directory_ = "";
  input_file_ = "";
  output_file_ = "";
  environment_ = "";
}

void PipeMgr::set_environment(const char* name, const char* value) {
  environment_ = name;
  environment_ << "=" << value;
}

status_t PipeMgr::add_arg(const char* arg) {
  return (arg_list_.AddItem(reinterpret_cast<void*>(strdup(arg))) ? B_OK
                                                                  : B_ERROR);
}

void PipeMgr::set_working_directory(const char* path) {
  working_directory_ = path;
}

void PipeMgr::set_input_file(const char* path) {
  // The child reads this file as its stdin (for what a shell would do with "<")
  input_file_ = path;
}

void PipeMgr::set_output_file(const char* path) {
  // pipe() without pipes writes the child's stdout into this file, created or
  // emptied (for what a shell would do with ">")
  output_file_ = path;
}

thread_id PipeMgr::spawn(int* outdes, int* errdes) const {
  // Construct the argv vector
  const int32 argc = arg_list_.CountItems();
  if (argc == 0) {
    return B_ERROR;
  }

  char** argv = (char**)malloc((static_cast<size_t>(argc) + 1) * sizeof(char*));
  if (argv == nullptr) {
    return B_NO_MEMORY;
  }
  for (int32 i = 0; i < argc; i++) {
    argv[i] = (char*)arg_list_.ItemAtFast(i);
  }
  argv[argc] = nullptr;

  posix_spawn_file_actions_t actions;
  posix_spawn_file_actions_init(&actions);
  posix_spawn_file_actions_addopen(
      &actions, STDIN_FILENO,
      input_file_.Length() > 0 ? input_file_.String() : "/dev/null", O_RDONLY,
      0);
  if (outdes != nullptr) {
    posix_spawn_file_actions_adddup2(&actions, outdes[1], STDOUT_FILENO);
  } else if (output_file_.Length() > 0) {
    posix_spawn_file_actions_addopen(&actions, STDOUT_FILENO,
                                     output_file_.String(),
                                     O_WRONLY | O_CREAT | O_TRUNC, 0666);
  } else {
    posix_spawn_file_actions_addopen(&actions, STDOUT_FILENO, "/dev/null",
                                     O_WRONLY, 0);
  }
  if (errdes != nullptr) {
    posix_spawn_file_actions_adddup2(&actions, errdes[1], STDERR_FILENO);
  } else {
    posix_spawn_file_actions_addopen(&actions, STDERR_FILENO, "/dev/null",
                                     O_WRONLY, 0);
  }
  if (working_directory_.Length() > 0) {
    posix_spawn_file_actions_addchdir_np(&actions, working_directory_.String());
  }

  // The environment: Beezer's, with the variable of set_environment() in place
  // of its own
  std::vector<char*> environment;
  if (environment_.Length() > 0) {
    const size_t name_length =
        static_cast<size_t>(environment_.FindFirst('=')) + 1;
    for (char** variable = environ; *variable != nullptr; variable++) {
      if (strncmp(*variable, environment_.String(), name_length) != 0) {
        environment.push_back(*variable);
      }
    }
    environment.push_back(const_cast<char*>(environment_.String()));
    environment.push_back(nullptr);
  }

  pid_t pid = -1;
  const int result =
      posix_spawnp(&pid, argv[0], &actions, nullptr, argv,
                   environment.empty() ? environ : environment.data());
  posix_spawn_file_actions_destroy(&actions);
  free(static_cast<void*>(argv));

  return result == 0 ? (thread_id)pid : B_ERROR;
}

thread_id PipeMgr::pipe(int* outdes, int* errdes) const {
  // The pipes are closed on exec: the child gets its ends as stdout and
  // stderr (dup2() clears the flag), no other child inherits them.
  if (pipe2(outdes, O_CLOEXEC) != 0) {
    return B_ERROR;
  }
  if (pipe2(errdes, O_CLOEXEC) != 0) {
    close(outdes[0]);
    close(outdes[1]);
    return B_ERROR;
  }

  const thread_id app_thread = spawn(outdes, errdes);
  if (app_thread < 0) {
    // The callers close the pipes only when they got a process
    close(outdes[0]);
    close(outdes[1]);
    close(errdes[0]);
    close(errdes[1]);
  }

  return app_thread;
}

thread_id PipeMgr::pipe(int* outdes) const {
  if (pipe2(outdes, O_CLOEXEC) != 0) {
    return B_ERROR;
  }

  // stderr goes nowhere (Haiku's version made a pipe for it and closed it,
  // which made a program writing there fail on a broken pipe)
  const thread_id app_thread = spawn(outdes, nullptr);
  if (app_thread < 0) {
    close(outdes[0]);
    close(outdes[1]);
  }

  return app_thread;
}

void PipeMgr::pipe() const {
  // Runs the program to its end; its output goes into the output file or
  // nowhere (Haiku's version made pipes nobody read, which a program writing
  // more than a pipe holds would have waited on forever)
  const thread_id app_thread = spawn(nullptr, nullptr);
  if (app_thread >= 0) {
    status_t exit_code = 0;
    wait_for_thread(app_thread, &exit_code);
  }
}

PipeMgr& PipeMgr::operator<<(const char* arg) {
  add_arg(arg);
  return *this;
}

PipeMgr& PipeMgr::operator<<(const BString& arg) {
  add_arg(arg.String());
  return *this;
}

void PipeMgr::print_to_stream() const {
  for (int32 i = 0L; i < arg_list_.CountItems(); i++) {
    printf("%s ", (char*)arg_list_.ItemAtFast(i));
  }

  printf("\n");
}

}  // namespace beezer

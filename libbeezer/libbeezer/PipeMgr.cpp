/*
 * Copyright (c) 2009, Ramshankar (aka Teknomancer)
 * All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without modification,
 * are permitted provided that the following conditions are met:
 *
 * -> Redistributions of source code must retain the above copyright notice, this
 *    list of conditions and the following disclaimer.
 * -> Redistributions in binary form must reproduce the above copyright notice,
 *    this list of conditions and the following disclaimer in the documentation
 *    and/or other materials provided with the distribution.
 * -> Neither the name of the author nor the names of its contributors may
 *    be used to endorse or promote products derived from this software without
 *    specific prior written permission.
 *
 * THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS" AND
 * ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED
 * WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE
 * DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDER OR CONTRIBUTORS BE LIABLE
 * FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL
 * DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR
 * SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER
 * CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY,
 * OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
 * OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */

#include <String.h>

#include <errno.h>
#include <fcntl.h>
#include <malloc.h>
#include <spawn.h>
#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include <unistd.h>

#include <vector>

#include <libbeezer/PipeMgr.hpp>

extern char** environ;


// NewGUI port: the archive programs are started with posix_spawnp() instead
// of Haiku's load_image(). Haiku's version pointed this process' stdout and
// stderr at the pipes for the moment of load_image(), which other threads
// would see as well; here only the child gets the pipes (and /dev/null as
// stdin, so that no program waits for an answer), and the working directory
// is set for the child alone (SetWorkingDirectory(), where the archivers
// called chdir() for the whole process). The thread_id returned is the
// child's process id, a team for resume_thread() and wait_for_thread() (see
// HaikuKits' thread.cpp); the child runs at once, resume_thread() is
// harmless.



PipeMgr::PipeMgr()
{
}



PipeMgr::~PipeMgr()
{
    FlushArgs();
}



void PipeMgr::FlushArgs()
{
    int32 count = m_argList.CountItems();
    for (int32 i = 0; i < count; i++)
        free(m_argList.RemoveItem((int32)0));

    m_argList.MakeEmpty();
    m_workingDirectory = "";
    m_inputFile = "";
    m_outputFile = "";
    m_environment = "";
}



void PipeMgr::SetEnvironment(const char* name, const char* value)
{
    m_environment = name;
    m_environment << "=" << value;
}



status_t PipeMgr::AddArg(const char* arg)
{
    return (m_argList.AddItem(reinterpret_cast<void*>(strdup(arg))) == true ? B_OK : B_ERROR);
}



void PipeMgr::SetWorkingDirectory(const char* path)
{
    m_workingDirectory = path;
}



void PipeMgr::SetInputFile(const char* path)
{
    // The child reads this file as its stdin (for what a shell would do with "<")
    m_inputFile = path;
}



void PipeMgr::SetOutputFile(const char* path)
{
    // Pipe() without pipes writes the child's stdout into this file, created or emptied (for
    // what a shell would do with ">")
    m_outputFile = path;
}



thread_id PipeMgr::Spawn(int* outdes, int* errdes) const
{
    // Construct the argv vector
    int32 argc = m_argList.CountItems();
    if (argc == 0)
        return B_ERROR;

    char** argv = (char**)malloc((argc + 1) * sizeof(char*));
    if (argv == NULL)
        return B_NO_MEMORY;
    for (int32 i = 0; i < argc; i++)
        argv[i] = (char*)m_argList.ItemAtFast(i);
    argv[argc] = NULL;

    posix_spawn_file_actions_t actions;
    posix_spawn_file_actions_init(&actions);
    posix_spawn_file_actions_addopen(&actions, STDIN_FILENO,
        m_inputFile.Length() > 0 ? m_inputFile.String() : "/dev/null", O_RDONLY, 0);
    if (outdes != NULL)
        posix_spawn_file_actions_adddup2(&actions, outdes[1], STDOUT_FILENO);
    else if (m_outputFile.Length() > 0)
        posix_spawn_file_actions_addopen(&actions, STDOUT_FILENO, m_outputFile.String(),
            O_WRONLY | O_CREAT | O_TRUNC, 0666);
    else
        posix_spawn_file_actions_addopen(&actions, STDOUT_FILENO, "/dev/null", O_WRONLY, 0);
    if (errdes != NULL)
        posix_spawn_file_actions_adddup2(&actions, errdes[1], STDERR_FILENO);
    else
        posix_spawn_file_actions_addopen(&actions, STDERR_FILENO, "/dev/null", O_WRONLY, 0);
    if (m_workingDirectory.Length() > 0)
        posix_spawn_file_actions_addchdir_np(&actions, m_workingDirectory.String());

    // The environment: Beezer's, with the variable of SetEnvironment() in place of its own
    std::vector<char*> environment;
    if (m_environment.Length() > 0)
    {
        size_t nameLength = m_environment.FindFirst('=') + 1;
        for (char** variable = environ; *variable != NULL; variable++)
        {
            if (strncmp(*variable, m_environment.String(), nameLength) != 0)
                environment.push_back(*variable);
        }
        environment.push_back(const_cast<char*>(m_environment.String()));
        environment.push_back(NULL);
    }

    pid_t pid = -1;
    int result = posix_spawnp(&pid, argv[0], &actions, NULL, argv,
                              environment.empty() ? environ : environment.data());
    posix_spawn_file_actions_destroy(&actions);
    free(static_cast<void*>(argv));

    return result == 0 ? (thread_id)pid : B_ERROR;
}



thread_id PipeMgr::Pipe(int* outdes, int* errdes) const
{
    // The pipes are closed on exec: the child gets its ends as stdout and
    // stderr (dup2() clears the flag), no other child inherits them.
    if (pipe2(outdes, O_CLOEXEC) != 0)
        return B_ERROR;
    if (pipe2(errdes, O_CLOEXEC) != 0)
    {
        close(outdes[0]);
        close(outdes[1]);
        return B_ERROR;
    }

    thread_id appThread = Spawn(outdes, errdes);
    if (appThread < 0)
    {
        // The callers close the pipes only when they got a process
        close(outdes[0]);
        close(outdes[1]);
        close(errdes[0]);
        close(errdes[1]);
    }

    return appThread;
}



thread_id PipeMgr::Pipe(int* outdes) const
{
    if (pipe2(outdes, O_CLOEXEC) != 0)
        return B_ERROR;

    // stderr goes nowhere (Haiku's version made a pipe for it and closed it,
    // which made a program writing there fail on a broken pipe)
    thread_id appThread = Spawn(outdes, NULL);
    if (appThread < 0)
    {
        close(outdes[0]);
        close(outdes[1]);
    }

    return appThread;
}



void PipeMgr::Pipe() const
{
    // Runs the program to its end; its output goes into the output file or nowhere (Haiku's version
    // made pipes nobody read, which a program writing more than a pipe holds
    // would have waited on forever)
    thread_id appThread = Spawn(NULL, NULL);
    if (appThread >= 0)
    {
        status_t exitCode;
        wait_for_thread(appThread, &exitCode);
    }
}



PipeMgr& PipeMgr::operator << (const char* arg)
{
    AddArg(arg);
    return *this;
}



PipeMgr& PipeMgr::operator << (const BString& arg)
{
    AddArg(arg.String());
    return *this;
}



void PipeMgr::PrintToStream() const
{
    for (int32 i = 0L; i < m_argList.CountItems(); i++)
        printf("%s ", (char*)m_argList.ItemAtFast(i));

    printf("\n");
}

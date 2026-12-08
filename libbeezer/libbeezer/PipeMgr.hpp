/*
 * Copyright (c) 2011, Ramshankar (aka Teknomancer)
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

#ifndef _PIPE_MGR_H
#define _PIPE_MGR_H

#include <libbeezer/export.hpp>

#include <OS.h>
#include <List.h>
#include <String.h>
#include <SupportDefs.h>

/*!
	\brief Runs an archive program without a shell.

	The arguments are collected with AddArg() or operator<<(), the first one
	is the program, searched in \c PATH. Pipe() starts it with posix_spawnp():
	no shell reads a file name, so no name from an archive becomes an option
	or a command. Its standard input is \c /dev/null or the file of
	SetInputFile(); its output goes into the pipes the caller passes, into the
	file of SetOutputFile() or nowhere.
*/
class LIBBEEZER_EXPORT PipeMgr
{
    public:
        PipeMgr();
        virtual ~PipeMgr();

        //! Removes the arguments, the working directory, the files and the environment variable.
        void               FlushArgs();
        //! Adds an argument (copied); the first one names the program. B_OK, or B_ERROR.
        status_t           AddArg(const char* argv);
        //! The directory the program runs in; empty for Beezer's.
        void               SetWorkingDirectory(const char* path);
        //! The file the program reads as its standard input (a shell's "<").
        void               SetInputFile(const char* path);
        //! The file Pipe() without pipes writes the program's standard output into, created or
        //! emptied (a shell's ">").
        void               SetOutputFile(const char* path);
        //! One environment variable the program gets in place of Beezer's (until FlushArgs()),
        //! such as TZ=UTC for a program whose times are to be read as UTC.
        void               SetEnvironment(const char* name, const char* value);
        //! Runs the program to its end; its standard output goes into the output file or
        //! nowhere, its standard error nowhere.
        void               Pipe() const;
        //! Starts the program with its standard output into a new pipe: \a outdes receives the
        //! pipe's read and write end. Returns the process, or a negative error, in which case the
        //! pipe is closed again.
        thread_id          Pipe(int* outdes) const;
        //! As Pipe(int*), with standard error into a second pipe \a errdes.
        thread_id          Pipe(int* outdes, int* errdes) const;
        //! Prints the arguments to standard output, for debugging.
        void               PrintToStream() const;

        //! Adds an argument, as AddArg().
        PipeMgr& operator   << (const char* arg);
        //! Adds an argument, as AddArg().
        PipeMgr& operator   << (const BString& arg);

    protected:
        //! Starts the program with the given pipes (NULL: see Pipe()); the process or B_ERROR.
        thread_id          Spawn(int* outdes, int* errdes) const;

        BList              m_argList;               //!< The arguments, strdup()ed.
        BString            m_workingDirectory,      //!< See SetWorkingDirectory().
                           m_inputFile,             //!< See SetInputFile().
                           m_outputFile,            //!< See SetOutputFile().
                           m_environment;           //!< "name=value" of SetEnvironment().
};

#endif /* _PIPE_MGR_H */

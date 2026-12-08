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

class LIBBEEZER_EXPORT PipeMgr
{
    public:
        PipeMgr();
        virtual ~PipeMgr();

        // Additional hooks
        void               FlushArgs();
        status_t           AddArg(const char* argv);
        void               SetWorkingDirectory(const char* path);
        void               SetInputFile(const char* path);
        void               SetOutputFile(const char* path);
        // NewGUI port: one environment variable the program gets in place of Beezer's (until
        // FlushArgs()), such as TZ=UTC for a program whose times are to be read as UTC
        void               SetEnvironment(const char* name, const char* value);
        void               Pipe() const;
        thread_id          Pipe(int* outdes) const;
        thread_id          Pipe(int* outdes, int* errdes) const;
        void               PrintToStream() const;

        // Custom operators
        PipeMgr& operator   << (const char* arg);
        PipeMgr& operator   << (BString arg);

    protected:
        thread_id          Spawn(int* outdes, int* errdes) const;

        // Protected members
        BList              m_argList;
        BString            m_workingDirectory,
                           m_inputFile,
                           m_outputFile,
                           m_environment;
};

#endif /* _PIPE_MGR_H */

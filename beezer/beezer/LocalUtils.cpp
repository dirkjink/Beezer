/*
 * Copyright (c) 2009, Ramshankar (aka Teknomancer)
 * Copyright (c) 2011, Chris Roberts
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

#include <Entry.h>
#include <Path.h>
#include <String.h>

#include <libngui/Menu.hpp>
#include <libngui/MenuItem.hpp>

#include <spawn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <errno.h>

#include <thread>

#include <beezer/LangStrings.hpp>
#include <beezer/LocalUtils.hpp>

extern char** environ;



namespace {


// Starts \a program with \a argument and lets it run on its own; a thread waits for it, so that
// no zombie is left
bool StartDetached(const char* program, const char* argument)
{
    const char* argv[] = {program, argument, NULL};
    pid_t pid = -1;
    if (posix_spawnp(&pid, program, NULL, NULL, const_cast<char**>(argv), environ) != 0)
        return false;

    std::thread([pid]()
    {
        int status;
        while (waitpid(pid, &status, 0) < 0 && errno == EINTR)
            ;
    }).detach();
    return true;
}


} // namespace



bool OpenEntry(const char* tempDirPath, const char* entryPath, bool openWith)
{
    BString extractedFilePath;
    extractedFilePath << tempDirPath << "/";
    extractedFilePath << entryPath;

    BEntry entry(extractedFilePath.String());
    if (entry.Exists() == false)
        return false;

    BPath pathOfEntry;
    entry.GetPath(&pathOfEntry);

    // Take appropriate action, either open/open with...
    if (openWith == false)
        return StartDetached("xdg-open", pathOfEntry.Path());

    OpenWithDesktop(pathOfEntry.Path());
    return true;
}



void OpenWithDesktop(const char* path)
{
    // GNOME's chooser of applications (gio open --ask); without gio the default application
    const char* argv[] = {"gio", "open", "--ask", path, NULL};
    pid_t pid = -1;
    if (posix_spawnp(&pid, "gio", NULL, NULL, const_cast<char**>(argv), environ) != 0)
    {
        StartDetached("xdg-open", path);
        return;
    }

    std::thread([pid]()
    {
        int status;
        while (waitpid(pid, &status, 0) < 0 && errno == EINTR)
            ;
    }).detach();
}



void OpenFolder(const char* path)
{
    BEntry entry(path);
    if (entry.Exists() == true)
        StartDetached("xdg-open", path);
}



BString CommaFormatString(off_t num)
{
    // Taken from OpenTracker iirc.
    // Eg; if num is 2500 then its "2,500" is returned
    char numStr[256];
    snprintf(numStr, sizeof(numStr), "%lld", (long long)num);
    uint32 length = strlen(numStr);
    BString bytes;
    if (length >= 4)
    {
        uint32 charsTillComma = length % 3;
        if (charsTillComma == 0)
            charsTillComma = 3;

        uint32 numberIndex = 0;
        while (numStr[numberIndex])
        {
            bytes += numStr[numberIndex++];
            if (--charsTillComma == 0 && numStr[numberIndex])
            {
                bytes += ',';
                charsTillComma = 3;
            }
        }
    }
    else
        bytes = numStr;

    return bytes;
}



int64 BytesFromString(char* text)
{
    if (!text)
        return 0;

    // Converts string to bytes, "text" needs to be 10.2 KB or 2 MB etc.
    char* end;
    double val = strtod(text, &end);            // Bytes
    if (strstr(text, "KiB"))                    // KB
        val *= kKBSize;
    else if (strstr(text, "MiB"))               // MB
        val *= kMBSize;
    else if (strstr(text, "GiB"))               // GB
        val *= kGBSize;
    else if (strstr(text, "TiB"))               // TB
        val *= kTBSize;

    return (int64)val;
}



BString LocaleStringFromBytes(int64 v)
{
    BString str;
    if (v > -1)
    {
        char buf[50];
        if (v > (1024LL * 1024LL * 1024LL * 1024LL))
            snprintf(buf, sizeof(buf), "%.2f %s", ((double)v) / (1024LL * 1024LL * 1024LL * 1024LL), str(S_PREFIX_TB));
        else if (v > (1024LL * 1024LL * 1024LL))
            snprintf(buf, sizeof(buf), "%.2f %s", ((double)v) / (1024LL * 1024LL * 1024LL), str(S_PREFIX_GB));
        else if (v > (1024LL * 1024LL))
            snprintf(buf, sizeof(buf), "%.2f %s", ((double)v) / (1024LL * 1024LL), str(S_PREFIX_MB));
        else if (v > (1024LL))
            snprintf(buf, sizeof(buf), "%.2f %s", ((double)v) / 1024LL, str(S_PREFIX_KB));
        else
            snprintf(buf, sizeof(buf), "%lld %s", (long long)v, str(S_PREFIX_BYTES));

        str = buf;
    }
    else
        str = "-";

    return str;
}



void SetTargetForMenuRecursive(BMenu* menu, const BMessenger& target)
{
    // Sets the target of all items of the menu and of its submenus
    menu->SetTargetForItems(target);
    for (int32 i = 0; i < menu->CountItems(); i++)
    {
        if (BMenu* submenu = menu->ItemAt(i)->Submenu())
            SetTargetForMenuRecursive(submenu, target);
    }
}

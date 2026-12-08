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

#include <Debug.h>
#include <Entry.h>
#include <libngui/Message.hpp>
#include <Path.h>
#include <string.h>
#include <strings.h>
#include <limits.h>
#include <stdlib.h>
#include <File.h>
#include <NodeInfo.h>
#include <libngui/Messenger.hpp>
#include <Directory.h>
#include <libngui/Menu.hpp>
#include <libngui/MenuItem.hpp>

#include <stdlib.h>
#include <unistd.h>
#include <malloc.h>
#include <fstream>

#include <libbeezer/archivers/LhaArchiver.hpp>
#include <libbeezer/archivers/LhaStrings.hpp>
#include <libbeezer/ArchiveEntry.hpp>
#include <libbeezer/AppUtils.hpp>








LhaArchiver::LhaArchiver()
{
    // The list of supported mimetypes by this add-on, note the first (index 0) mime-type
    // in the list will be the one that will be used while creating files using this add-on
    m_mimeList.AddItem(strdup("application/x-lzh"));
    m_mimeList.AddItem(strdup("application/x-lharc"));
    m_mimeList.AddItem(strdup("application/lzh"));
    m_mimeList.AddItem(strdup("application/lharc"));
    SetArchiveType("lha");
    SetArchiveExtension(".lzh");

    m_error = BZR_DONE;
    m_extractOnly = false;
    // Detect lha binary
    if (IsBinaryFound(m_lhaPath, BZR_ARK) == false)
    {
        m_error = BZR_BINARY_MISSING;
        return;
    }

    // NewGUI port: lhasa, whose lha (a link to lhasa) cannot make or change archives
    char realPath[PATH_MAX];
    if (realpath(m_lhaPath, realPath) != NULL)
    {
        const char* leaf = strrchr(realPath, '/');
        m_extractOnly = strncmp(leaf != NULL ? leaf + 1 : realPath, "lhasa", 5) == 0;
    }
}



bool LhaArchiver::CanCreateArchives() const
{
    return m_extractOnly == false;
}



bool LhaArchiver::CanAddFiles() const
{
    return m_extractOnly == false;
}



bool LhaArchiver::CanDeleteFiles() const
{
    return m_extractOnly == false;
}



status_t LhaArchiver::ReadOpen(FILE* fp)
{
    const uint16 len = B_PATH_NAME_LENGTH + 500;
    char lineString[len],
         permStr[len], sizeStr[len], uidgidStr[len], methodStr[len], packedStr[len], ratioStr[len], dayStr[len],
         monthStr[len], yearStr[len], hourStr[len], minuteStr[len], secondStr[len], dateStr[90], crcStr[len],
         pathStr[len];
    // NewGUI port: every field as long as a line, so that no field of a line overruns its buffer
    // (Haiku's fixed sizes were overrun by a long name or size), and empty when sscanf() does not
    // reach it

    // Lha doesn't report the time for files (only date) hence we use the modification time of the
    // archive along with the corresponding date reported by lha
    time_t modTime;
    tm mod_tm;
    BEntry archiveEntry(m_archivePath.Path(), true);
    archiveEntry.GetModificationTime(&modTime);
    localtime_r(&modTime, &mod_tm);
    sprintf(hourStr, "%d", mod_tm.tm_hour);
    sprintf(minuteStr, "%d", mod_tm.tm_min);
    sprintf(secondStr, "%d", mod_tm.tm_sec);

    // NewGUI port: the loops end when fgets() reads nothing (Haiku's version went on with the last
    // line, or with an uninitialized one for an empty listing, until feof())
    bool more;
    do
        more = fgets(lineString, len, fp) != NULL;
    while (more && (strstr(lineString, "----------") == NULL));

    more = more && fgets(lineString, len, fp) != NULL;

    while (more && (strstr(lineString, "----------") == NULL))
    {
        StripNewline(lineString);

        if (strncmp(lineString, "[generic]", 9) == 0)
        {
            ClearFields({permStr, sizeStr, uidgidStr, methodStr, packedStr, ratioStr, dayStr, monthStr,
                        yearStr, hourStr, minuteStr, secondStr, crcStr, pathStr});
            sscanf(lineString,
                   "%[^ ] %[0-9] %[0-9] %[^ ] %[^ ] %[^ ] %[^ ] %[^ ] %[^ ]%[^\n]", permStr, packedStr, sizeStr,
                   ratioStr, methodStr, crcStr, monthStr, dayStr, yearStr, pathStr);
        }
        else
        {
            ClearFields({permStr, sizeStr, uidgidStr, methodStr, packedStr, ratioStr, dayStr, monthStr,
                        yearStr, hourStr, minuteStr, secondStr, crcStr, pathStr});
            sscanf(lineString,
                   "%[^ ] %[^ ] %[0-9] %[0-9] %[^ ] %[^ ] %[^ ] %[^ ] %[0-9] %[^ ]%[^\n]",
                   permStr, uidgidStr, packedStr, sizeStr, ratioStr, methodStr, crcStr, monthStr, dayStr, yearStr,
                   pathStr);
        }

        // Workaround bug fix for files/folder with space before them
        BString pathString = pathStr;
        pathString.Remove(0, 1);

        BString monthStrCorrect;
        monthStrCorrect << MonthStrToNum(monthStr);

        // Stupid lha! for directories and some other files reports time in-place of year,
        // fix that with current system year
        if (strstr(yearStr, ":"))
            sprintf(yearStr, "%d", mod_tm.tm_year);

        struct tm timeStruct; time_t timeValue;
        MakeTime(&timeStruct, &timeValue, dayStr, (char*)monthStrCorrect.String(), yearStr, hourStr,
                 minuteStr, secondStr);
        FormatDate(dateStr, 60, &timeStruct);

        // Check to see if last char of pathStr = '/' add it as folder, else as a file
        int32 pathLength = pathString.Length() - 1;
        if ((pathLength >= 0 && pathString[pathLength] == '/') || permStr[0] == 'd')
        {
            m_entriesList.AddItem(new ArchiveEntry(true, pathString.String(), sizeStr, packedStr, dateStr,
                                                   timeValue, methodStr, crcStr));
        }
        else
        {
            m_entriesList.AddItem(new ArchiveEntry(false, pathString.String(), sizeStr, packedStr, dateStr,
                                                   timeValue, methodStr, crcStr));
        }

        more = fgets(lineString, len, fp) != NULL;
    }

    return BZR_DONE;
}



status_t LhaArchiver::Open(entry_ref* ref, BMessage* /*fileList*/)
{
    m_archiveRef = *ref;
    m_archivePath.SetTo(ref);

    m_pipeMgr.FlushArgs();
    m_pipeMgr << m_lhaPath << "-v" << m_archivePath.Path();

    FILE* out, *err;
    int outdes[2], errdes[2];
    thread_id tid = m_pipeMgr.Pipe(outdes, errdes);

    if (tid == B_ERROR || tid == B_NO_MEMORY)
        return B_ERROR;        // Handle lha unloadable error here

    status_t exitCode;
    resume_thread(tid);

    close(errdes[1]);
    close(outdes[1]);

    out = fdopen(outdes[0], "r");
    exitCode = ReadOpen(out);

    fclose(out);

    err = fdopen(errdes[0], "r");
    exitCode = Archiver::ReadErrStream(err, ":  zipfile is empty");
    fclose(err);

    return exitCode;
}



status_t LhaArchiver::Extract(entry_ref* refToDir, BMessage* message, BMessenger* progress,
                              volatile bool* cancel)
{
    BEntry dirEntry;
    entry_ref dirRef;

    dirEntry.SetTo(refToDir);
    status_t exitCode = BZR_DONE;
    if (progress)        // Perform output directory checking only when a messenger is passed
    {
        if (dirEntry.Exists() == false || dirEntry.IsDirectory() == false)
            return BZR_EXTRACT_DIR_INIT_ERROR;
    }

    BPath dirPath(refToDir);
    BEntry archiveEntry(&m_archiveRef, true);
    if (archiveEntry.Exists() == false)
        return BZR_ARCHIVE_PATH_INIT_ERROR;

    int32 count = 0L;
    if (message)
    {
        count = CountPaths(message);
        if (count < 0)
            return BZR_UNKNOWN;
    }

    // Setup argv, fill with selection names if needed
    BString comboArg = "-xfw="; comboArg << dirPath.Path();

    m_pipeMgr.FlushArgs();
    m_pipeMgr << m_lhaPath << comboArg.String() << m_archivePath.Path();

    int32 i = 0L;
    for (; i < count; i ++)
    {
        const char* pathString = NULL;
        pathString = PathAt(message, i);
        if (pathString != NULL)
            m_pipeMgr << SupressWildcards(pathString);
    }

    FILE* out;
    int outdes[2], errdes[2];
    thread_id tid = m_pipeMgr.Pipe(outdes, errdes);

    if (tid == B_ERROR || tid == B_NO_MEMORY)
        return B_ERROR;           // Handle lha unloadable error here

    if (progress)
        resume_thread(tid);
    else
        WaitReadingAway(tid, outdes);

    close(errdes[1]);
    close(outdes[1]);

    if (progress)
    {
        out = fdopen(outdes[0], "r");
        exitCode = ReadExtract(out, progress, cancel);
        fclose(out);
    }
    else
        close(outdes[0]);

    close(errdes[0]);

    // Send signal to quit archiver only AFTER pipes are closed
    if (exitCode == BZR_CANCEL_ARCHIVER)
        TerminateThread(tid);

    m_pipeMgr.FlushArgs();
    return exitCode;
}



status_t LhaArchiver::ReadExtract(FILE* fp, BMessenger* progress, volatile bool* cancel)
{
    // Reads output of lha while extracting files and updates progress window (thru messenger)
    char lineString[928];
    BString buf;


    while (fgets(lineString, 927, fp))
    {
        if (cancel && *cancel == true)
            return BZR_CANCEL_ARCHIVER;

        StripNewline(lineString);
        buf = lineString;
        int32 found = buf.FindLast("- Melting  :");

        // Don't report making of directories (only files)
        if (found > 0)
        {
            buf.Truncate(found - 1);
            SendProgress(progress, LeafFromPath(buf.String()));
        }
    }

    return BZR_DONE;
}



status_t LhaArchiver::Test(char*& outputStr, BMessenger* progress, volatile bool* cancel)
{
    // Setup the archive testing process
    BEntry archiveEntry(&m_archiveRef, true);
    if (archiveEntry.Exists() == false)
    {
        outputStr = NULL;
        return BZR_ARCHIVE_PATH_INIT_ERROR;
    }

    m_pipeMgr.FlushArgs();
    m_pipeMgr << m_lhaPath << "-t" << m_archivePath.Path();

    FILE* out, *err;
    int outdes[2], errdes[2];
    thread_id tid = m_pipeMgr.Pipe(outdes, errdes);

    if (tid == B_ERROR || tid == B_NO_MEMORY)
    {
        outputStr = NULL;        // Handle lha unloadable error here
        return B_ERROR;
    }

    resume_thread(tid);

    close(outdes[1]);
    out = fdopen(outdes[0], "r");
    status_t exitCode = ReadTest(out, outputStr, progress, cancel);
    close(errdes[1]);
    if (exitCode != BZR_CANCEL_ARCHIVER)
    {
        err = fdopen(errdes[0], "r");
        BString errStreamContent;
        Archiver::ReadStream(err, errStreamContent);
        if (errStreamContent.Length() > 0)
            exitCode = BZR_ERRSTREAM_FOUND;

        fclose(out);
        fclose(err);

        if (exitCode == BZR_ERRSTREAM_FOUND)
        {
            BString outStr = outputStr;
            delete[] outputStr;
            outStr << "\n" << errStreamContent << "\n";
            outputStr = new char[strlen(outStr.String()) + 1];
            strcpy(outputStr, outStr.String());
        }
    }

    // Send signal to quit thread only AFTER pipes are closed
    if (exitCode == BZR_CANCEL_ARCHIVER)
        TerminateThread(tid);

    return exitCode;
}



status_t LhaArchiver::ReadTest(FILE* fp, char*& outputStr, BMessenger* progress, volatile bool* cancel)
{
    // Simply read the entire output of the test process and dump it to the error window (though it need not
    // be an error, it will simply report the output of lha -t
    status_t exitCode = BZR_DONE;
    BString fullOutputStr;


    while (1)
    {
        BString buf;
        int c;
        while (1)
        {
            c = fgetc(fp);
            if (c == EOF || c == '\r' || c == '\n')
                break;
            buf << (char)c;
        }
        if (c == EOF)
            break;

        if (cancel && *cancel == true)
        {
            exitCode = BZR_CANCEL_ARCHIVER;
            break;
        }

        if (c == '\r')
            continue;
        else if (c == '\n')
        {
            fullOutputStr << buf.String() << "\n";
            int32 found = buf.FindLast("- Tested");

            if (found > 0)
            {
                buf.Truncate(found - 1);
                SendProgress(progress, LeafFromPath(buf.String()));
            }
        }
    }

    outputStr = new char[fullOutputStr.Length() + 1];
    strcpy(outputStr, fullOutputStr.String());

    return exitCode;
}



bool LhaArchiver::SupportsFolderEntity() const
{
    // This means lha binary will not delete entire folders given the folder name, we need to be
    // passed either a wildcard like folder/* or each entry inside the folder
    return false;
}



bool LhaArchiver::CanPartiallyOpen() const
{
    // Here is why we cannot partially open - the lha binary does NOT report adding of folders (or its
    // content) when both files & folders are being added, hence we need to reload each time - oh well
    return false;
}



status_t LhaArchiver::Add(bool /*createMode*/, const char* relativePath, BMessage* message, BMessage* addedPaths,
                          BMessenger* progress, volatile bool* cancel)
{
    // NewGUI port: lhasa cannot
    if (m_extractOnly)
        return BZR_NOT_SUPPORTED;

    // Don't EVER check if archive exist (FOR LHA ONLY) this is because when all files from an open lha ark are
    // deleted, (lha binary) deletes the archive itself
    m_pipeMgr.FlushArgs();
    char level[16];
    BMenu* ratioMenu = m_settingsMenu->FindItem(kLevel0)->Menu();

    BString buf = "-a";
    if (IsMarked(kGenericArk))
        buf << "g";

    sprintf(level, "%d", (int)ratioMenu->FindMarkedIndex());
    buf << level;
    m_pipeMgr << m_lhaPath << buf.String() << m_archivePath.Path();

    int32 count = 0L;
    count = CountPaths(message);
    if (count < 0)
        return BZR_UNKNOWN;

    int32 i = 0L;
    for (; i < count; i ++)
    {
        const char* pathString = NULL;
        pathString = PathAt(message, i);
        if (pathString != NULL)
            m_pipeMgr << pathString;
    }

    FILE* out, *err;
    int outdes[2], errdes[2];

    if (relativePath)
        m_pipeMgr.SetWorkingDirectory(relativePath);

    thread_id tid = m_pipeMgr.Pipe(outdes, errdes);

    if (tid == B_ERROR || tid == B_NO_MEMORY)
        return B_ERROR;        // Handle lha unloadable error here

    resume_thread(tid);
    close(errdes[1]);
    close(outdes[1]);

    BString outputStr;
    out = fdopen(outdes[0], "r");
    status_t exitCode = ReadAdd(out, addedPaths, progress, cancel);
    if (exitCode != BZR_CANCEL_ARCHIVER)
    {
        err = fdopen(errdes[0], "r");
        exitCode = Archiver::ReadErrStream(err);
        fclose(err);
    }
    fclose(out);

    // Send signal to quit archiver only AFTER pipes are closed
    if (exitCode == BZR_CANCEL_ARCHIVER)
        TerminateThread(tid);

    m_pipeMgr.FlushArgs();
    SetMimeType();
    return exitCode;
}



status_t LhaArchiver::ReadAdd(FILE* fp, BMessage* addedPaths, BMessenger* progress, volatile bool* cancel)
{
    // Read output while adding files to archive
    status_t exitCode = BZR_DONE;

    while (1)
    {
        BString buf;
        int c;
        while (1)
        {
            c = fgetc(fp);
            if (c == EOF || c == '\r' || c == '\n')
                break;
            buf << (char)c;
        }
        if (c == EOF)
            break;

        if (cancel && *cancel == true)
        {
            exitCode = BZR_CANCEL_ARCHIVER;
            break;
        }

        if (c == '\r')
            continue;
        else if (c == '\n')
        {
            int32 found = buf.FindLast("- Frozen(");
            if (found > 0)
            {
                buf.Truncate(found - 1);
                (void)addedPaths->AddString(kPath, buf.String());
                SendProgress(progress, LeafFromPath(buf.String()));
            }
        }
    }

    return exitCode;
}



status_t LhaArchiver::Delete(char*& outputStr, BMessage* message, BMessenger* progress,
                             volatile bool* cancel)
{
    // NewGUI port: lhasa cannot
    if (m_extractOnly)
        return BZR_NOT_SUPPORTED;

    // Setup deleting process
    BEntry archiveEntry(&m_archiveRef, true);
    if (archiveEntry.Exists() == false)
    {
        outputStr = NULL;
        return BZR_ARCHIVE_PATH_INIT_ERROR;
    }

    int32 count = 0L;
    if (message)
    {
        count = CountPaths(message);
        if (count < 0)
            return BZR_UNKNOWN;
    }

    m_pipeMgr.FlushArgs();
    m_pipeMgr << m_lhaPath << "-d" << m_archivePath.Path();

    int32 i = 0L;
    for (; i < count; i ++)
    {
        const char* pathString = NULL;
        pathString = PathAt(message, i);
        if (pathString != NULL)
            m_pipeMgr << SupressWildcardSet(pathString);
        // Use SupressWildcardSet (which does not suppress * character as lha needs * to delete folders fully)
    }

    FILE* out, *err;
    int outdes[2], errdes[2];
    thread_id tid = m_pipeMgr.Pipe(outdes, errdes);

    if (tid == B_ERROR || tid == B_NO_MEMORY)
    {
        outputStr = NULL;        // Handle lha unloadable error here
        return B_ERROR;
    }

    resume_thread(tid);

    close(errdes[1]);
    close(outdes[1]);

    out = fdopen(outdes[0], "r");
    status_t exitCode = ReadDelete(out, outputStr, progress, cancel);
    if (exitCode != BZR_CANCEL_ARCHIVER)
    {
        err = fdopen(errdes[0], "r");
        exitCode = Archiver::ReadErrStream(err);
        fclose(err);
    }
    fclose(out);

    // Send signal to quit thread only AFTER pipes are closed
    if (exitCode == BZR_CANCEL_ARCHIVER)
        TerminateThread(tid);

    m_pipeMgr.FlushArgs();
    SetMimeType();
    return exitCode;
}



status_t LhaArchiver::ReadDelete(FILE* fp, char*& /*outputStr*/, BMessenger* progress,
                                 volatile bool* cancel)
{
    const int32 len = B_PATH_NAME_LENGTH + sizeof("Delete ") - 1 + 2;
    char lineString[len];


    while (fgets(lineString, len - 1, fp))
    {
        if (cancel && *cancel == true)
            return BZR_CANCEL_ARCHIVER;

        StripNewline(lineString);
        if (strncmp(lineString, "delete ", 7) == 0)
        {
            SendProgress(progress, FinalPathComponent(TextAfter(lineString, 7)));
        }
    }

    return BZR_DONE;
}



status_t LhaArchiver::Create(BPath* archivePath, const char* relPath, BMessage* fileList, BMessage* addedPaths,
                             BMessenger* progress, volatile bool* cancel)
{
    // NewGUI port: lhasa cannot
    if (m_extractOnly)
        return BZR_NOT_SUPPORTED;

    // true=>normalize path, which means everything otherthan the leaf must exist,
    // meaning we have everything ready and only need to create the leaf (by add)
    m_archivePath.SetTo(archivePath->Path(), NULL, true);

    status_t result = Add(true, relPath, fileList, addedPaths, progress, cancel);

    // Once creating is done, set m_archiveRef to pointed to the existing archive file
    if (result == BZR_DONE)
    {
        BEntry tempEntry(m_archivePath.Path(), true);
        if (tempEntry.Exists())
            tempEntry.GetRef(&m_archiveRef);

        SetMimeType();
    }

    return result;
}



int8 LhaArchiver::MonthStrToNum(const char* month) const
{
    // Converts "Jan", "Feb" etc to 1, 2 etc.
    if (strcasecmp(month, "Jan") == 0) return 1;
    if (strcasecmp(month, "Feb") == 0) return 2;
    if (strcasecmp(month, "Mar") == 0) return 3;
    if (strcasecmp(month, "Apr") == 0) return 4;
    if (strcasecmp(month, "May") == 0) return 5;
    if (strcasecmp(month, "Jun") == 0) return 6;
    if (strcasecmp(month, "Jul") == 0) return 7;
    if (strcasecmp(month, "Aug") == 0) return 8;
    if (strcasecmp(month, "Sep") == 0) return 9;
    if (strcasecmp(month, "Oct") == 0) return 10;
    if (strcasecmp(month, "Nov") == 0) return 11;
    if (strcasecmp(month, "Dec") == 0) return 12;

    return 1;
}



void LhaArchiver::BuildDefaultMenu()
{
    std::unique_ptr<BMenuItem> item;

    SetSettingsMenu(std::make_unique<BMenu>(m_typeStr));

    // Build the header-level sub-menu
    auto ratioMenu = std::make_unique<BMenu>(kHeaderLevel);
    ratioMenu->SetRadioMode(true);

    ratioMenu->AddItem(std::make_unique<BMenuItem>(kLevel0, nullptr));
    ratioMenu->AddItem(std::make_unique<BMenuItem>(kLevel1, nullptr));
    ratioMenu->AddItem(std::make_unique<BMenuItem>(kLevel2, nullptr));

    ratioMenu->FindItem(kLevel2)->SetMarked(true);

    // Build the "Other options" sub-menu
    auto otherMenu = std::make_unique<BMenu>(kOtherOptions);
    otherMenu->SetRadioMode(false);

    item = std::make_unique<BMenuItem>(kGenericArk, std::make_unique<BMessage>(BZR_MENUITEM_SELECTED));
    item->SetMarked(false);
    otherMenu->AddItem(std::move(item));

    // Add sub-menus to settings menu
    m_settingsMenu->AddItem(std::move(ratioMenu));
    m_settingsMenu->AddItem(std::move(otherMenu));
}



void LhaArchiver::SetMimeType()
{
    // It seems the lha binary resets the mime-type of archives to "application/octet-stream", after
    // operations such as delete, add, create - this function sets it back to the correct type
    BNode node(m_archivePath.Path());
    if (node.InitCheck() == B_OK)
    {
        BNodeInfo nodeInfo(&node);
        nodeInfo.SetType((const char*)m_mimeList.ItemAtFast(0L));
    }
}



// NewGUI port: in place of the add-on's load_archiver() (see Archivers.cpp)
Archiver* NewLhaArchiver()
{
    return new LhaArchiver();
}

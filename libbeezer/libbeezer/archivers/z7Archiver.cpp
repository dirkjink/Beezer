/*
 * Copyright (c) 2009, Ramshankar (aka Teknomancer)
 * Copyright (c) 2011, Chris Roberts
 * Copyright (c) 2011, Marcin Konicki (aka ahwayakchih)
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
#include <String.h>
#include <File.h>
#include <NodeInfo.h>
#include <libngui/Messenger.hpp>
#include <Directory.h>
#include <libngui/Menu.hpp>
#include <libngui/MenuItem.hpp>

#include <stdlib.h>
#include <unistd.h>
#include <malloc.h>

#include <algorithm>

#include <libbeezer/archivers/z7Archiver.hpp>
#include <libbeezer/archivers/z7Strings.hpp>
#include <libbeezer/ArchiveEntry.hpp>
#include <libbeezer/AppUtils.hpp>








z7Archiver::z7Archiver()
{
    // The list of supported mimetypes by this add-on, note the first (index 0) mime-type
    // in the list will be the one that will be used while creating files using this add-on
    m_mimeList.AddItem(strdup("application/x-7z-compressed"));
    m_mimeList.AddItem(strdup("application/x-7zip-compressed"));
    m_mimeList.AddItem(strdup("application/x-7zip"));
    m_mimeList.AddItem(strdup("application/7zip"));
    SetArchiveType("7zip");
    SetArchiveExtension(".7z");

    m_error = BZR_DONE;
    // Detect 7z binary
    if (IsBinaryFound(m_7zPath, BZR_ARK) == false)
    {
        m_error = BZR_BINARY_MISSING;
        return;
    }
}



status_t z7Archiver::ReadOpen(FILE* fp)
{
    const uint16 len = B_PATH_NAME_LENGTH + 500;
    char lineString[len],
         attrStr[len], sizeStr[len], packedStr[len], dayStr[len],
         monthStr[len], yearStr[len], hourStr[len], minuteStr[len], secondStr[len], dateStr[90],
         pathStr[len];
    // NewGUI port: every field as long as a line, so that no field of a line overruns its buffer
    // (Haiku's fixed sizes were overrun by a long name or size), and empty when sscanf() does not
    // reach it. The rows are those between the two lines of dashes; Haiku's version skipped 17 lines of
    // p7zip's header, which 7-Zip 23 (Linux distributions since 2024) prints with other lines
    bool inTable = false;

    while (fgets(lineString, len, fp))
    {
        if (strncmp(lineString, "-------------------", 19) == 0)
        {
            if (inTable)
                break;
            inTable = true;
            continue;
        }
        if (inTable == false)
            continue;

        StripNewline(lineString);
        packedStr[0] = 0;

        ClearFields({attrStr, sizeStr, packedStr, dayStr, monthStr, yearStr, hourStr, minuteStr, secondStr,
                    pathStr});
        sscanf(lineString,
               "%[0-9]-%[0-9]-%[0-9] %[0-9]:%[0-9]:%[0-9] %[^ ] %[0-9] %[0-9]", yearStr, monthStr, dayStr,
               hourStr, minuteStr, secondStr, attrStr, sizeStr, packedStr);

        // packed size is not there if file is in solid block with others, only first from block has packed
        // size which shows size for whole block.
        if (!strcmp(packedStr, ""))
            strcpy(packedStr, "0");

        // file name always starts from 53rd char (NewGUI port: only if the line reaches it, cut to
        // the buffer and always terminated; Haiku's version read past a shorter line, and strncpy()
        // left a name of the buffer's length unterminated)
        size_t lineLength = strlen(lineString);
        const char* name = lineLength > 53 ? lineString + 53 : "";
        size_t nameLength = std::min(strlen(name), sizeof(pathStr) - 2);    // room for "/" and NUL
        memcpy(pathStr, name, nameLength);
        pathStr[nameLength] = '\0';
        if (pathStr[0] == '\0')
            continue;

        struct tm timeStruct; time_t timeValue;
        MakeTime(&timeStruct, &timeValue, dayStr, monthStr, yearStr, hourStr, minuteStr, secondStr);
        // NewGUI port: the listing is in UTC (Open() runs 7za with TZ=UTC); the date shows in local time
        timeValue = timegm(&timeStruct);
        localtime_r(&timeValue, &timeStruct);
        FormatDate(dateStr, 60, &timeStruct);

        // Check if it's directory
        if (strstr(attrStr, "D") != NULL)
        {
            // Beezer's window will not show empty directory if it doesn't have "/" at the and of name :(
            strcpy(pathStr + strlen(pathStr), "/");

            m_entriesList.AddItem(new ArchiveEntry(true, pathStr, sizeStr, packedStr, dateStr, timeValue,
                                                   "", ""));
        }
        else
        {
            m_entriesList.AddItem(new ArchiveEntry(false, pathStr, sizeStr, packedStr, dateStr, timeValue,
                                                   "", ""));
        }
    }

    return BZR_DONE;
}



status_t z7Archiver::Open(entry_ref* ref, BMessage* /*fileList*/)
{
    m_archiveRef = *ref;
    m_archivePath.SetTo(ref);

    m_pipeMgr.FlushArgs();
    m_pipeMgr << m_7zPath << "l" << m_archivePath.Path();
    // NewGUI port: 7-Zip 23 converts the times to local time with the offset of today, not of the
    // file's date (a date in summer shows an hour early in winter); in UTC there is nothing to
    // convert, and ReadOpen() reads the times as UTC
    m_pipeMgr.SetEnvironment("TZ", "UTC");

    FILE* out;
    int outdes[2], errdes[2];
    thread_id tid = m_pipeMgr.Pipe(outdes, errdes);

    if (tid == B_ERROR || tid == B_NO_MEMORY)
        return B_ERROR;        // Handle 7zip unloadable error here

    status_t exitCode;
    resume_thread(tid);

    close(errdes[1]);
    close(outdes[1]);

    out = fdopen(outdes[0], "r");
    exitCode = ReadOpen(out);
    fclose(out);

    close(errdes[0]);

    return exitCode;
}



status_t z7Archiver::Extract(entry_ref* refToDir, BMessage* message, BMessenger* progress,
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
    m_pipeMgr.FlushArgs();
    BString combo("-o");
    combo << dirPath.Path();
    m_pipeMgr << m_7zPath << "x" << "-bb1" << combo.String();

    if (progress)    // Only enable extract options when user is NOT viewing
    {
        if (IsMarked(kNoOverwrite))
            m_pipeMgr << "-aos";
        else if (IsMarked(kRenameExisting))
            m_pipeMgr << "-aot";
        else if (IsMarked(kRenameExtracted))
            m_pipeMgr << "-aou";
        else
            m_pipeMgr << "-aoa";
    }
    else
        m_pipeMgr << "-aoa";

    combo = Password();
    if (combo != "")
        combo.Prepend("-p");
    else
        combo.Prepend("-p-");
    m_pipeMgr << combo.String();
    m_pipeMgr << m_archivePath.Path();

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
        return B_ERROR;           // Handle 7zip unloadable error here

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



status_t z7Archiver::ReadExtract(FILE* fp, BMessenger* progress, volatile bool* cancel)
{
    status_t exitCode = BZR_DONE;

    // Reads output of 7zip while extracting files and updates progress window (thru messenger)
    char lineString[928];
    BString buf;


    while (fgets(lineString, 927, fp))
    {
        if (cancel && *cancel == true)
            return BZR_CANCEL_ARCHIVER;

        StripNewline(lineString);
        buf = lineString;
        int32 found = buf.FindFirst("Extracting");

        // NewGUI port: 7-Zip 23 names the file after "- ", and starts with "Extracting archive: <path>"
        if (strncmp(lineString, "Extracting archive:", 19) == 0)
            continue;
        if (found == 0 || strncmp(lineString, "- ", 2) == 0)
        {
            BString error;
            if (found == 0)
                buf.ReplaceFirst("Extracting  ", "");
            else
                buf.Remove(0, 2);
            found = buf.FindLast("     ");
            if (found > 0)
            {
                error = buf.String() + found + 5;
                buf.Truncate(found);
                exitCode = BZR_ERRSTREAM_FOUND;
            }

            SendProgress(progress, LeafFromPath(buf.String()), error.Length() > 0 ? error.String() : NULL);
        }
        else if (buf.FindFirst("No files to process") == 0)
        {
            SendProgress(progress, NULL, "Files not found");
            exitCode = BZR_ERROR;
        }
    }

    return exitCode;
}



status_t z7Archiver::Test(char*& outputStr, BMessenger* progress, volatile bool* cancel)
{
    // Setup the archive testing process
    BEntry archiveEntry(&m_archiveRef, true);
    if (archiveEntry.Exists() == false)
    {
        outputStr = NULL;
        return BZR_ARCHIVE_PATH_INIT_ERROR;
    }

    m_pipeMgr.FlushArgs();
    m_pipeMgr << m_7zPath << "t" << "-bb1";

    // 0.07: Added password input while testing, also
    //        Added "-bd" flag to disable percentage display in output
    BString combo = Password();
    if (combo != "")
        combo.Prepend("-p");
    else
        combo.Prepend("-p-");

    m_pipeMgr << "-bd" << combo.String() << m_archivePath.Path();

    FILE* out;
    int outdes[2], errdes[2];
    thread_id tid = m_pipeMgr.Pipe(outdes, errdes);

    if (tid == B_ERROR || tid == B_NO_MEMORY)
    {
        outputStr = NULL;        // Handle 7zip unloadable error here
        return B_ERROR;
    }

    resume_thread(tid);

    close(outdes[1]);
    close(errdes[1]);

    // 7za outputs everything to stderr, so 7zip worker redirects everything to stdout
    out = fdopen(outdes[0], "r");
    status_t exitCode = ReadTest(out, outputStr, progress, cancel);
    fclose(out);

    close(errdes[0]);

    // Send signal to quit thread only AFTER pipes are closed
    if (exitCode == BZR_CANCEL_ARCHIVER)
        TerminateThread(tid);

    return exitCode;
}



status_t z7Archiver::ReadTest(FILE* fp, char*& outputStr, BMessenger* progress, volatile bool* cancel)
{
    // Simply read the entire output of the test process and dump it to the error window (though it need not
    // be an error, it will simply report the output of 7za t
    status_t exitCode = BZR_DONE;
    BString fullOutputStr;


    bool startedActualTest = false;
    bool errFlag = false;
    char lineString[999];

    while (fgets(lineString, 998, fp))
    {
        if (cancel && *cancel == true)
        {
            exitCode = BZR_CANCEL_ARCHIVER;
            break;
        }

        StripNewline(lineString);
        fullOutputStr << lineString << "\n";

        // Skip blank lines
        if (strlen(lineString) > 1)
        {
            char* testingStr = lineString;
            testingStr += CountCharsInFront(testingStr, ' ');

            if (strncmp(testingStr, "Testing archive:", 16) == 0)         // NewGUI port: 7-Zip 23
                startedActualTest = true;     // NOLINT(bugprone-branch-clone): before "Testing", which names a file
            else if (strncmp(testingStr, "Testing", 7) == 0 || strncmp(testingStr, "T ", 2) == 0)
            {
                BString pathStr = testingStr;
                pathStr.Remove(0, testingStr[1] == ' ' ? 2 : 12);         // Removes "T " or "Testing     "

                // Trim right side spaces as this is only a test operation
                while (pathStr.Length() > 0 && pathStr[pathStr.Length() - 1] == ' ')     // Trim right hand side spaces
                    pathStr.RemoveLast(" ");

                SendProgress(progress, FinalPathComponent(pathStr.String()));
            }
            else if (strncmp(testingStr, "Processing archive:", 19) == 0)         // test process started
                startedActualTest = true;
            else if (strncmp(testingStr, "Everything is Ok", 16) == 0 && errFlag == false)
            {
                // Important we check this before error, error should be the last to be checked
                exitCode = BZR_DONE;
                // Set startedActualTest to false after we've found this string
                // Newer versions of 7za have output after this
                startedActualTest = false;
            }
            else if (startedActualTest == true)
            {
                // Check for empty archive warning, in which case it isn't an error, so skip setting errFlag
                // (NewGUI port: nor the archive's properties 7-Zip 23 lists, "--" and "Name = value")
                if (strncmp(testingStr, "No files to process", 19) != 0 && strcmp(testingStr, "--") != 0
                    && strstr(testingStr, " = ") == NULL)
                {
                    // most possibly an error as test has started and it isn't one of the above lines
                    errFlag = true;
                    exitCode = BZR_ERRSTREAM_FOUND;
                }
            }
        }
    }

    outputStr = new char[fullOutputStr.Length() + 1];
    strcpy(outputStr, fullOutputStr.String());

    return exitCode;
}



bool z7Archiver::SupportsFolderEntity() const
{
    // p7zip will delete whole folder with it's content given folder name
    return true;
}



bool z7Archiver::CanReplaceFiles() const
{
    // TODO: if p7zip can't replace files in solid blocks, maybe we should return false here if we notice
    //    that archive contains any blocks?
    // In any case, if we return false, Beezer will reload the entire archive for every addition
    return true;
}



bool z7Archiver::CanPartiallyOpen() const
{
    // TODO: when p7zip gets fixed output for progress info, and we can be sure about file names (right now it
    //    adds space chars after file name, which makes handling file names with space chars at the end impossible),
    //    make this return true, so there will be no need to list archive each time
    return false;
}



bool z7Archiver::SupportsPassword() const
{
    return true;
}



status_t z7Archiver::Add(bool createMode, const char* relativePath, BMessage* message, BMessage* addedPaths,
                         BMessenger* progress, volatile bool* cancel)
{
    // Don't check if archive exists in createMode, otherwise check
    if (createMode == false)
    {
        BEntry archiveEntry(&m_archiveRef, true);
        if (archiveEntry.Exists() == false)
            return BZR_ARCHIVE_PATH_INIT_ERROR;
    }

    m_pipeMgr.FlushArgs();

    char level[16];
    BMenu* ratioMenu = m_settingsMenu->FindItem(kLevel0)->Menu();
    sprintf(level, "-mx%.1s", ratioMenu->FindMarked()->Label().c_str());
    m_pipeMgr << m_7zPath << "a" << "-bb1" << level;

    if (IsMarked(kMultiThreaded))
        m_pipeMgr << "-mmt";

    BString combo = Password();
    if (combo != "")
    {
        combo.Prepend("-p");
        m_pipeMgr << combo.String();
    }

    // 7za can't delete/update files inside solid blocks :(
    // Delete/update works only on whole solid block (so all files in such block have to be targeted).
    // Also files inside solid blocks do not show compressed size.
    // Of course using -msoff will not help with handling solid blocks in archives made by other apps.
    if (!IsMarked(kUseSolidBlocks))
        m_pipeMgr << "-ms=off";

    // 0.07: Added "-bd" switch to prevent percentage display in output
    m_pipeMgr << "-bd" << m_archivePath.Path();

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

    // 7z[a] outputs everything to stderr! so 7zip worker redirects everything to stdout
    FILE* out;
    int outdes[2], errdes[2];

    if (relativePath)
        m_pipeMgr.SetWorkingDirectory(relativePath);

    thread_id tid = m_pipeMgr.Pipe(outdes, errdes);

    if (tid == B_ERROR || tid == B_NO_MEMORY)
        return B_ERROR;        // Handle 7zip unloadable error here

    resume_thread(tid);
    close(errdes[1]);
    close(outdes[1]);

    out = fdopen(outdes[0], "r");
    status_t exitCode = ReadAdd(out, addedPaths, progress, cancel);
    fclose(out);

    close(errdes[0]);

    // Send signal to quit archiver only AFTER pipes are closed
    if (exitCode == BZR_CANCEL_ARCHIVER)
        TerminateThread(tid);

    m_pipeMgr.FlushArgs();
    SetMimeType();
    return exitCode;
}



status_t z7Archiver::ReadAdd(FILE* fp, BMessage* addedPaths, BMessenger* progress, volatile bool* cancel)
{
    // Read output while adding files to archive
    status_t exitCode = BZR_DONE;
    BMessage updateMessage(BZR_UPDATE_PROGRESS), reply('DUMB');
    (void)updateMessage.AddFloat("delta", 1.0);

    char lineString[999];
    bool noError = false;

    while (fgets(lineString, 998, fp))
    {
        if (cancel && *cancel == true)
        {
            exitCode = BZR_CANCEL_ARCHIVER;
            break;
        }

        StripNewline(lineString);
        bool newFormat = strncmp(lineString, "+ ", 2) == 0;         // NewGUI port: 7-Zip 23
        if (newFormat || strncmp(lineString, "Compressing  ", 13) == 0)
        {
            BString filePath = TextAfter(lineString, newFormat ? 2 : 13);
            const char* fileName = FinalPathComponent(filePath.String());

            // Don't update progress bar for folders
            if (fileName[0] != '\0' && fileName[strlen(fileName) - 1] != '/' && progress)
            {
                SendProgress(progress, fileName);
            }

            (void)addedPaths->AddString(kPath, filePath.String());
        }
        else if (strncmp(lineString, "Everything is Ok", 16) == 0)
            noError = true;
    }

    if (noError == false)
        exitCode = BZR_ERRSTREAM_FOUND;

    return exitCode;

//    int readingPercent = 0;
//    while (1)
//    {
//        BString buf;
//        int c;
//        while (1)
//        {
//           c = fgetc (fp);
//           if (c == EOF || c == '\r' || c == '\n')
//           {
//               readingPercent = 0;
//               break;
//           }
//           else if (c == '')
//           {
//               readingPercent++;
//               if (readingPercent == 1 && currentFileName.Length() < 1)
//                  break;
//           }
//           else if (c == '%' && readingPercent > 0)
//           {
//               readingPercent = 0;
//               break;
//           }
//           else
//               buf << (char)c;
//        }
//
//        if (c == EOF)
//           break;
//
//        if (cancel && *cancel == true)
//        {
//           exitCode = BZR_CANCEL_ARCHIVER;
//           break;
//        }
//
//        if (c == '\r')
//           continue;
//        else if (c == '' && readingPercent == 1 && currentFileName.Length() < 1)
//        {
//           int32 found = buf.FindFirst ("Compressing");
//           if (found == 0)
//           {
//               buf.ReplaceFirst ("Compressing  ", "");
//               // TODO: again problem with spaces... p7zip puts space chars between file name and  staring percents
//               //        since it's just for reading progress output we can leave those spaces for now.
//               //        When p7zip will fix that, we can add better checking here ;)
//               currentFileName = buf;
//
//               // TODO: uncomment this when Beezer will let for partial updates (ie. 25%, 33%...).
//               //updateMessage.RemoveName ("text");
//               //updateMessage.AddString ("text", LeafFromPath (buf.String()));
//               //updateMessage.ReplaceFloat("delta", 0.1);
//               //progress->SendMessage (&updateMessage, &reply);
//           }
//        }
//        else if (c == '%')
//        {
//           int percent = atoi(buf.String());
//           if (percent > 0)
//           {
//               // TODO: uncomment this when Beezer will let for partial updates (ie. 25%, 33%...).
//               //updateMessage.ReplaceFloat("delta", percent / 100);
//               //progress->SendMessage (&updateMessage, &reply);
//           }
//        }
//        else if (c == '\n' && currentFileName.Length() > 0)
//        {
//           // TODO: comment out this when Beezer will let for partial updates (ie. 25%, 33%...)?
//           updateMessage.RemoveName ("text");
//           updateMessage.AddString ("text", LeafFromPath (currentFileName.String()));
//
//           // TODO: uncomment this when Beezer will let for partial updates (ie. 25%, 33%...).
//           //updateMessage.ReplaceFloat("delta", 1.0);
//           progress->SendMessage (&updateMessage, &reply);
//           addedPaths->AddString (kPath, currentFileName.String());
//           currentFileName = "";
//        }
//        else
//        {
//           int32 found = buf.FindFirst("Error:");
//           if (found == 0) {
//               exitCode = BZR_ERRSTREAM_FOUND;
//           }
//        }
//    }

    return exitCode;
}



status_t z7Archiver::Delete(char*& outputStr, BMessage* message, BMessenger* progress,
                            volatile bool* cancel)
{
    // WARNING! 7z currently can't delete/update specific files in solid block, and will return
    //    error when trying to delete such file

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
    m_pipeMgr << m_7zPath << "d" << "-bb1" << m_archivePath.Path();

    int32 i = 0L;
    for (; i < count; i ++)
    {
        const char* pathString = NULL;
        pathString = PathAt(message, i);
        if (pathString != NULL)
            m_pipeMgr << SupressWildcardSet(pathString);
    }

    // 7z outputs everything to stderr!
    FILE* out;
    int outdes[2], errdes[2];
    thread_id tid = m_pipeMgr.Pipe(outdes, errdes);

    if (tid == B_ERROR || tid == B_NO_MEMORY)
    {
        outputStr = NULL;        // Handle 7zip unloadable error here
        return B_ERROR;
    }

    resume_thread(tid);

    close(errdes[1]);
    close(outdes[1]);

    out = fdopen(outdes[0], "r");
    status_t exitCode = ReadDelete(out, outputStr, progress, cancel);
    fclose(out);

    close(errdes[0]);

    // Send signal to quit thread only AFTER pipes are closed
    if (exitCode == BZR_CANCEL_ARCHIVER)
        TerminateThread(tid);

    m_pipeMgr.FlushArgs();
    SetMimeType();
    return exitCode;
}



status_t z7Archiver::ReadDelete(FILE* fp, char*& outputStr, BMessenger* /*progress*/,
                                volatile bool* cancel)
{
    status_t exitCode = B_ERROR;
    BString fullOutputStr;

    const int32 len = B_PATH_NAME_LENGTH + sizeof("Delete ") - 1 + 2;
    char lineString[len];


    while (fgets(lineString, len - 1, fp))
    {
        if (cancel && *cancel == true)
            return BZR_CANCEL_ARCHIVER;

        StripNewline(lineString);
        fullOutputStr << lineString << "\n";

        if (strstr(lineString, "Everything is Ok") == lineString)
            exitCode = BZR_DONE;

        if (strstr(lineString, "Error:") == lineString)
            exitCode = BZR_ERRSTREAM_FOUND;
    }

    outputStr = new char[fullOutputStr.Length() + 1];
    strcpy(outputStr, fullOutputStr.String());
    return exitCode;
}



status_t z7Archiver::Create(BPath* archivePath, const char* relPath, BMessage* fileList, BMessage* addedPaths,
                            BMessenger* progress, volatile bool* cancel)
{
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



void z7Archiver::BuildDefaultMenu()
{
    std::unique_ptr<BMenuItem> item;

    SetSettingsMenu(std::make_unique<BMenu>(m_typeStr));

    // Build the header-level sub-menu
    auto ratioMenu = std::make_unique<BMenu>(kCompressionLevel);
    ratioMenu->SetRadioMode(true);

    ratioMenu->AddItem(std::make_unique<BMenuItem>(kLevel0, nullptr));
    ratioMenu->AddItem(std::make_unique<BMenuItem>(kLevel1, nullptr));
    ratioMenu->AddItem(std::make_unique<BMenuItem>(kLevel5, nullptr));
    ratioMenu->AddItem(std::make_unique<BMenuItem>(kLevel7, nullptr));
    ratioMenu->AddItem(std::make_unique<BMenuItem>(kLevel9, nullptr));

    ratioMenu->FindItem(kLevel5)->SetMarked(true);

    // Build the "While adding" sub-menu
    auto addMenu = std::make_unique<BMenu>(kAdding);
    addMenu->SetRadioMode(false);

    item = std::make_unique<BMenuItem>(kUseSolidBlocks, std::make_unique<BMessage>(BZR_MENUITEM_SELECTED));
    item->SetMarked(false);
    addMenu->AddItem(std::move(item));

    item = std::make_unique<BMenuItem>(kMultiThreaded, std::make_unique<BMessage>(BZR_MENUITEM_SELECTED));
    item->SetMarked(true);
    addMenu->AddItem(std::move(item));

    // Build the "While extracting" sub-menu
    auto extractMenu = std::make_unique<BMenu>(kExtracting);
    extractMenu->SetRadioMode(true);

    extractMenu->AddItem(std::make_unique<BMenuItem>(kOverwrite, nullptr));
    extractMenu->AddItem(std::make_unique<BMenuItem>(kNoOverwrite, nullptr));
    extractMenu->AddItem(std::make_unique<BMenuItem>(kRenameExisting, nullptr));
    extractMenu->AddItem(std::make_unique<BMenuItem>(kRenameExtracted, nullptr));

    extractMenu->FindItem(kOverwrite)->SetMarked(true);

    // Add sub-menus to settings menu
    m_settingsMenu->AddItem(std::move(ratioMenu));
    m_settingsMenu->AddItem(std::move(addMenu));
    m_settingsMenu->AddItem(std::move(extractMenu));
}



void z7Archiver::SetMimeType()
{
    // It seems the 7zip binary resets the mime-type of archives to "application/octet-stream", after
    // operations such as delete, add, create - this function sets it back to the correct type
    BNode node(m_archivePath.Path());
    if (node.InitCheck() == B_OK)
    {
        BNodeInfo nodeInfo(&node);
        nodeInfo.SetType((const char*)m_mimeList.ItemAtFast(0L));
    }
}



// NewGUI port: in place of the add-on's load_archiver() (see Archivers.cpp)
Archiver* Newz7Archiver()
{
    return new z7Archiver();
}

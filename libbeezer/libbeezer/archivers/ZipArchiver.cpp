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
#include <fstream>

#include <libbeezer/archivers/ZipArchiver.hpp>
#include <libbeezer/archivers/ZipStrings.hpp>
#include <libbeezer/ArchiveEntry.hpp>
#include <libbeezer/AppUtils.hpp>








ZipArchiver::ZipArchiver()
{
    // The list of supported mimetypes by this add-on, note the first (index 0) mime-type
    // in the list will be the one that will be used while creating files using this add-on
    m_mimeList.AddItem(strdup("application/zip"));
    m_mimeList.AddItem(strdup("application/x-zip"));
    m_mimeList.AddItem(strdup("application/x-zip-compressed"));
    SetArchiveType("zip");
    SetArchiveExtension(".zip");

    m_error = BZR_DONE;
    // Detect zip, unzip binary
    if (IsBinaryFound(m_unzipPath, BZR_UNARK) == false ||
            IsBinaryFound(m_zipPath, BZR_ARK) == false)
    {
        m_error = BZR_BINARY_MISSING;
        return;
    }

    // Detect zipnote binary (optional)
    if (IsBinaryFound(m_zipnotePath, BZR_ZIPNOTE) == false)
    {
        m_error = BZR_OPTIONAL_BINARY_MISSING;
        m_zipnotePath[0] = '\0';
    }
}



status_t ZipArchiver::ReadOpen(FILE* fp)
{
    const uint16 len = B_PATH_NAME_LENGTH + 500;
    char lineString[len],
         sizeStr[len], methodStr[len], packedStr[len], ratioStr[len], dayStr[len],
         monthStr[len], yearStr[len], hourStr[len], minuteStr[len], dateStr[90], crcStr[len],
         pathStr[len];
    // NewGUI port: every field as long as a line, so that no field of a line overruns its buffer
    // (Haiku's fixed sizes were overrun by a long name or size), and empty when sscanf() does not
    // reach it

    // NewGUI port: the loops end when fgets() reads nothing (Haiku's version went on with the last
    // line, or with an uninitialized one for an empty listing, until feof())
    bool more;
    do
        more = fgets(lineString, len, fp) != NULL;
    while (more && (strstr(lineString, "--------") == NULL));

    more = more && fgets(lineString, len, fp) != NULL;

    while (more && (strstr(lineString, "--------") == NULL))
    {
        StripNewline(lineString);

        ClearFields({sizeStr, methodStr, packedStr, ratioStr, dayStr, monthStr, yearStr, hourStr, minuteStr,
                    crcStr, pathStr});
        sscanf(lineString,
               " %[0-9]  %[^ ] %[0-9]  %[^ ]  %[0-9]-%[0-9]-%[0-9] %[0-9]:%[0-9]  %[^ ]%[^\n]",
               sizeStr, methodStr, packedStr, ratioStr, monthStr, dayStr, yearStr, hourStr, minuteStr, crcStr,
               pathStr);

        // Workaround bug fix, for paths with space before
        BString pathString = pathStr;
        pathString.Remove(0, 2);

        // NewGUI port: Info-ZIP's unzip on Linux lists the date as year-month-day, Haiku's as
        // month-day-year; the order of the three numbers is told by the year's four digits
        if (strlen(monthStr) == 4)
        {
            char first[sizeof(monthStr)];
            strcpy(first, monthStr);
            strcpy(monthStr, dayStr);
            strcpy(dayStr, yearStr);
            strcpy(yearStr, first);
        }

        struct tm timeStruct; time_t timeValue;
        MakeTime(&timeStruct, &timeValue, dayStr, monthStr, yearStr, hourStr, minuteStr, "00");
        FormatDate(dateStr, 60, &timeStruct);

        // Check to see if last char of pathStr = '/' add it as folder, else as a file
        int32 pathLength = pathString.Length() - 1;
        if (pathLength >= 0 && pathString[pathLength] == '/')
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



status_t ZipArchiver::Open(entry_ref* ref, BMessage* fileList)
{
    m_archiveRef = *ref;
    m_archivePath.SetTo(ref);

    m_pipeMgr.FlushArgs();
    m_pipeMgr << m_unzipPath << "-v" << "-q" << m_archivePath.Path();

    if (fileList)
    {
        int32 count;
        const char* path;
        count = CountPaths(fileList);

        for (int32 i = --count; i >= 0; i--)
            if ((path = PathAt(fileList, i)) != NULL)
                m_pipeMgr << SupressWildcards(path);
    }

    FILE* out, *err;
    int outdes[2], errdes[2];
    thread_id tid = m_pipeMgr.Pipe(outdes, errdes);

    if (tid == B_ERROR || tid == B_NO_MEMORY)
        return B_ERROR;        // Handle unzip unloadable error here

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



status_t ZipArchiver::Extract(entry_ref* refToDir, BMessage* message, BMessenger* progress,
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
    m_pipeMgr << m_unzipPath;
    // NewGUI port: Haiku's unzip junks the file attributes with -J when "Extract attributes" is
    // off; Info-ZIP's unzip on Linux has no -J (it fails on it) and never restores Haiku's
    // attributes, so the setting changes nothing here
    m_pipeMgr << "-o";

    // For normal quick-extraction i.e. with no Progressbar don't junk directories
    if (!IsMarked(kDirExtract) && progress != NULL)
        m_pipeMgr << "-j";

    if (progress)    // Use extract options only when user is NOT viewing
    {
        if (IsMarked(kNoOverwrite))
            m_pipeMgr << "-n";
        else if (IsMarked(kUpdate))
            m_pipeMgr << "-u";
        else if (IsMarked(kUpdateOnly))
            m_pipeMgr << "-f";
    }

    m_pipeMgr << m_archivePath.Path() << "-d" << dirPath.Path();

    int32 i = 0L;
    for (; i < count; i ++)
    {
        const char* pathString = NULL;
        if ((pathString = PathAt(message, i)) != NULL)
            m_pipeMgr << SupressWildcards(pathString);
    }

    FILE* out;
    int outdes[2], errdes[2];
    thread_id tid = m_pipeMgr.Pipe(outdes, errdes);

    if (tid == B_ERROR || tid == B_NO_MEMORY)
        return B_ERROR;           // Handle unzip unloadable error here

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



status_t ZipArchiver::ReadExtract(FILE* fp, BMessenger* progress, volatile bool* cancel)
{
    // Reads output of unzip while extracting files and updates progress window (thru messenger)
    char lineString[728];


    while (fgets(lineString, 727, fp))
    {
        if (cancel && *cancel == true)
            return BZR_CANCEL_ARCHIVER;

        // The following -2 is because we somehow get 2 characters extra after filename (NewGUI port:
        // unzip ends the name with two spaces before the line break; a shorter line is no name)
        size_t lineLength = strlen(lineString);
        lineString[lineLength >= 3 ? lineLength - 3 : 0] = '\0';

        // Later must handle "error" and "file #no: error at offset" strings in unzip output
        if (strncmp(lineString, "  inflating:", 12) == 0 ||
                strncmp(lineString, " extracting:", 12) == 0 ||
                strncmp(lineString, "    linking:", 12) == 0)
        {
            SendProgress(progress, LeafFromPath(lineString));
        }
    }

    return BZR_DONE;
}



status_t ZipArchiver::Test(char*& outputStr, BMessenger* progress, volatile bool* cancel)
{
    // Setup the archive testing process
    BEntry archiveEntry(&m_archiveRef, true);
    if (archiveEntry.Exists() == false)
    {
        outputStr = NULL;
        return BZR_ARCHIVE_PATH_INIT_ERROR;
    }

    m_pipeMgr.FlushArgs();
    m_pipeMgr << m_unzipPath << "-t" << m_archivePath.Path();

    FILE* out;
    int outdes[2];
    thread_id tid = m_pipeMgr.Pipe(outdes);

    if (tid == B_ERROR || tid == B_NO_MEMORY)
    {
        outputStr = NULL;        // Handle unzip unloadable error here
        return B_ERROR;
    }

    resume_thread(tid);

    close(outdes[1]);
    out = fdopen(outdes[0], "r");
    status_t exitCode = ReadTest(out, outputStr, progress, cancel);
    fclose(out);

    // Send signal to quit thread only AFTER pipes are closed
    if (exitCode == BZR_CANCEL_ARCHIVER)
        TerminateThread(tid);

    return exitCode;
}



status_t ZipArchiver::ReadTest(FILE* fp, char*& outputStr, BMessenger* progress, volatile bool* cancel)
{
    // Simply read the entire output of the test process and dump it to the error window (though it need not
    // be an error, it will simply report the output of unzip -t
    status_t exitCode = BZR_ERRSTREAM_FOUND;
    char lineString[999];
    int32 lineCount = -1;
    BString fullOutputStr;

    bool errFlag = false;

    while (fgets(lineString, 998, fp))
    {
        if (cancel && *cancel == true)
        {
            exitCode = BZR_CANCEL_ARCHIVER;
            break;
        }

        StripNewline(lineString);
        fullOutputStr << lineString << "\n";
        lineCount++;

        // Skip first line which contains Archive: <path of archive> | We don't need this here
        if (lineCount > 0)
        {
            char* testingStr = lineString;
            testingStr += CountCharsInFront(testingStr, ' ');

            if (strncmp(testingStr, "testing:", 8) == 0)
            {
                // The format of testingStr is now "testing: path-here    OK"
                // Number of spaces between path and OK is 3, so simply
                // remove "OK" and "testing: ", then parse out just the filename from path
                BString pathStr = testingStr;
                pathStr.RemoveLast("OK");
                pathStr.RemoveLast("   ");
                while (pathStr.Length() > 0 && pathStr[pathStr.Length() - 1] == ' ')     // Trim right hand side spaces
                    pathStr.RemoveLast(" ");

                if (pathStr.ByteAt(pathStr.Length() - 1) != '/')
                {
                    SendProgress(progress, FinalPathComponent(TextAfter(pathStr.String(), 9)));
                }
            }
            else if (strncmp(testingStr, "No errors detected in", 21) == 0 && errFlag == false)
            {
                // Must be the last line if no error && no errors detected before (ie errFlag = false)
                exitCode = BZR_DONE;
            }
            else
            {
                // Special check for empty zip :)
                if (strstr(testingStr, "zipfile is empty"))
                {
                    exitCode = BZR_DONE;
                    continue;
                }
                else if (strstr(testingStr, "No errors detected in compressed data of"))
                {
                    // Special check (sometimes comments may cause BZR_ERRSTREAM_FOUND, but if in
                    // the end if it says "No errors" then the file is OKAY.
                    exitCode = BZR_DONE;
                    continue;
                }
                else
                {
                    // uh oh! something wrong - set error found flag to true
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



status_t ZipArchiver::GetComment(char*& commentStr)
{
    // Setup the comment retreiving process
    BString commentString;
    BEntry archiveEntry(&m_archiveRef, true);
    if (archiveEntry.Exists() == false)
    {
        commentStr = NULL;
        return BZR_ARCHIVE_PATH_INIT_ERROR;
    }

    m_pipeMgr.FlushArgs();
    m_pipeMgr << m_unzipPath << "-qq" << "-z" << m_archivePath.Path();

    FILE* out;
    int outdes[2];
    thread_id tid = m_pipeMgr.Pipe(outdes);

    if (tid == B_ERROR || tid == B_NO_MEMORY)
    {
        commentStr = NULL;        // Handle unzip unloadable error here
        return B_ERROR;
    }

    resume_thread(tid);

    close(outdes[1]);
    out = fdopen(outdes[0], "r");
    ReadStream(out, commentString);
    fclose(out);

    commentStr = new char [commentString.Length() + 1];
    strcpy(commentStr, commentString.String());

    return BZR_DONE;
}



status_t ZipArchiver::SetComment(char* commentStr, const char* tempDirPath)
{
    BEntry archiveEntry(&m_archiveRef, true);
    if (archiveEntry.Exists() == false)
    {
        commentStr = NULL;
        return BZR_ARCHIVE_PATH_INIT_ERROR;
    }

    // Make zipnote write the existing comments out to the temp file in temp dir
    BString outputString, tempFilePath = tempDirPath;
    tempFilePath << "/" << m_archivePath.Leaf() << "_bzr_.txt";

    m_pipeMgr.FlushArgs();
    m_pipeMgr << m_zipnotePath << m_archivePath.Path();

    FILE* out;
    int outdes[2];
    thread_id tid = m_pipeMgr.Pipe(outdes);

    if (tid == B_ERROR || tid == B_NO_MEMORY)
        return B_ERROR;        // Handle unzip unloadable error here

    resume_thread(tid);
    close(outdes[1]);

    // Read the current comment (if any) into outputString
    out = fdopen(outdes[0], "r");
    ReadStream(out, outputString);
    fclose(out);

    // Replace outputString (current comment) with new comment
    const char* uniqueIDLine = "@ (zip file comment below this line)";
    int32 index = outputString.FindLast(uniqueIDLine);
    if (index)
        outputString.Remove(index, outputString.Length() - index);

    outputString << uniqueIDLine << "\n" << commentStr;

    // Write the new comment file back to the temp file
    std::fstream fileStream(tempFilePath.String(), std::ios::out);
    if (fileStream)
        fileStream << outputString.String();

    fileStream.close();

    // Make zipnote write to the zipfile from the temp file, which it reads from stdin.
    // NewGUI port: Haiku's version ran "zipnote -w <archive> < <file>" with system(), which
    // a quote or $(...) in the archive's name turned into other commands; the file is the
    // child's stdin now
    m_pipeMgr.FlushArgs();
    m_pipeMgr << m_zipnotePath << "-w" << m_archivePath.Path();
    m_pipeMgr.SetInputFile(tempFilePath.String());
    m_pipeMgr.Pipe();
    m_pipeMgr.FlushArgs();

    return BZR_DONE;
}



bool ZipArchiver::SupportsComment() const
{
    // First let us check if the system has "zipnote" binary - this is what we will use to WRITE comments
    // to a zipfile - reading of comments from an existing zip file will be done using unzip itself
    return strlen(m_zipnotePath) > 0 ? true : false;
}



bool ZipArchiver::SupportsFolderEntity() const
{
    // This means zip binary will not delete entire folders given the folder name, we need to be
    // passed either a wildcard like folder/* or each entry inside the folder
    return false;
}



status_t ZipArchiver::Add(bool createMode, const char* relativePath, BMessage* message, BMessage* addedPaths,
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

    sprintf(level, "-%d", (int)ratioMenu->FindMarkedIndex());
    m_pipeMgr << m_zipPath << "-y" << level;
    if (IsMarked(kDirRecurse))
        m_pipeMgr << "-r";

    m_pipeMgr << m_archivePath.Path();

    int32 count = 0L;
    count = CountPaths(message);
    if (count < 0)
        return BZR_UNKNOWN;

    int32 i = 0L;
    for (; i < count; i ++)
    {
        const char* pathString = NULL;
        if ((pathString = PathAt(message, i)) != NULL)
            m_pipeMgr << pathString;
    }

    FILE* out, *err;
    int outdes[2], errdes[2];

    if (relativePath)
        m_pipeMgr.SetWorkingDirectory(relativePath);

    thread_id tid = m_pipeMgr.Pipe(outdes, errdes);

    if (tid == B_ERROR || tid == B_NO_MEMORY)
        return B_ERROR;        // Handle zip unloadable error here

    resume_thread(tid);
    close(errdes[1]);
    close(outdes[1]);

    BString outputStr;
    out = fdopen(outdes[0], "r");
    status_t exitCode = ReadAdd(out, addedPaths, progress, cancel);
    if (exitCode != BZR_CANCEL_ARCHIVER)
    {
        err = fdopen(errdes[0], "r");
        exitCode = Archiver::ReadErrStream(err, "zip warning: couldn't write complete file type");
        fclose(err);
    }
    fclose(out);

    // Send signal to quit archiver only AFTER pipes are closed
    if (exitCode == BZR_CANCEL_ARCHIVER)
        TerminateThread(tid);

    m_pipeMgr.FlushArgs();
    return exitCode;
}



status_t ZipArchiver::ReadAdd(FILE* fp, BMessage* addedPaths, BMessenger* progress, volatile bool* cancel)
{
    // Read output while adding files to archive
    status_t exitCode = BZR_DONE;
    char lineString[999];

    while (fgets(lineString, 998, fp))
    {
        if (cancel && *cancel == true)
        {
            exitCode = BZR_CANCEL_ARCHIVER;
            break;
        }


        StripNewline(lineString);
        if (strncmp(lineString, "  adding:", 9) == 0 || strncmp(lineString, "updating:", 9) == 0)
        {
            BString filePath = TextAfter(lineString, 10);
            int32 openBraceIndex = filePath.FindLast('(');
            if (openBraceIndex != B_ERROR)
                filePath.Remove(openBraceIndex - 1, filePath.Length() - openBraceIndex + 1);

            const char* fileName = FinalPathComponent(filePath.String());

            // Don't update progress bar for folders
            if (fileName[0] != '\0' && fileName[strlen(fileName) - 1] != '/' && progress)
            {
                SendProgress(progress, fileName);
            }

            (void)addedPaths->AddString(kPath, filePath.String());
        }
    }

    return exitCode;
}



status_t ZipArchiver::Delete(char*& outputStr, BMessage* message, BMessenger* progress,
                             volatile bool* cancel)
{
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
    m_pipeMgr << m_zipPath << m_archivePath.Path() << "-d";

    int32 i = 0L;
    for (; i < count; i ++)
    {
        const char* pathString = NULL;
        if ((pathString = PathAt(message, i)) != NULL)
            m_pipeMgr << SupressWildcardSet(pathString);
        // Use SupressWildcardSet (which does not supress * character as zip needs * to delete folders fully)
    }

    FILE* out, *err;
    int outdes[2], errdes[2];
    thread_id tid = m_pipeMgr.Pipe(outdes, errdes);

    if (tid == B_ERROR || tid == B_NO_MEMORY)
    {
        outputStr = NULL;        // Handle unzip unloadable error here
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
        BString errContent;
        Archiver::ReadStream(err, errContent);
        if (errContent.Length() > 1)
        {
            if (!(errContent.FindFirst("zip warning: zip file empty\n") >= 0
                    || errContent.FindFirst("zip warning: couldn't write complete file type") >= 0))
                exitCode = BZR_ERRSTREAM_FOUND;
        }

        fclose(err);
    }
    fclose(out);

    // Send signal to quit thread only AFTER pipes are closed
    if (exitCode == BZR_CANCEL_ARCHIVER)
        TerminateThread(tid);

    m_pipeMgr.FlushArgs();
    return exitCode;
}



status_t ZipArchiver::ReadDelete(FILE* fp, char*& /*outputStr*/, BMessenger* progress,
                                 volatile bool* cancel)
{
    char lineString[999];
    BString fullStr;


    while (fgets(lineString, 998, fp))
    {
        if (cancel && *cancel == true)
            return BZR_CANCEL_ARCHIVER;

        StripNewline(lineString);
        fullStr.Append(lineString);

        // Later must handle "error" and "file #no: error at offset" strings in unzip output. We shall
        // do this as soon as we get an erroraneous zip file. If we code this now, we can't test it
        if (strncmp(lineString, "deleting:", 9) == 0)
        {
            SendProgress(progress, FinalPathComponent(TextAfter(lineString, 9)));
        }
    }

    return BZR_DONE;
}



status_t ZipArchiver::Create(BPath* archivePath, const char* relPath, BMessage* fileList, BMessage* addedPaths,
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
    }

    return result;
}



void ZipArchiver::BuildDefaultMenu()
{
    std::unique_ptr<BMenuItem> item;

    SetSettingsMenu(std::make_unique<BMenu>(m_typeStr));

    // Build the compression-level sub-menu (sorry we can't avoid using english strings here)
    auto ratioMenu = std::make_unique<BMenu>(kCompressionLevel);
    ratioMenu->SetRadioMode(true);

    for (const char* level : {kLevel0, kLevel1, kLevel2, kLevel3, kLevel4, kLevel5, kLevel6, kLevel7,
                              kLevel8, kLevel9})
        ratioMenu->AddItem(std::make_unique<BMenuItem>(level, nullptr));

    ratioMenu->FindItem(kLevel9)->SetMarked(true);

    // Build the "While adding" sub-menu
    auto addMenu = std::make_unique<BMenu>(kAdding);
    addMenu->SetRadioMode(false);

    item = std::make_unique<BMenuItem>(kArchiveAttribs, std::make_unique<BMessage>(BZR_MENUITEM_SELECTED));
    item->SetMarked(true);
    addMenu->AddItem(std::move(item));

    item = std::make_unique<BMenuItem>(kDirRecurse, std::make_unique<BMessage>(BZR_MENUITEM_SELECTED));
    item->SetMarked(true);
    addMenu->AddItem(std::move(item));

    // Build the extract sub-menu
    auto extractMenu = std::make_unique<BMenu>(kExtracting);
    extractMenu->SetRadioMode(false);

    item = std::make_unique<BMenuItem>(kExtractAttribs, std::make_unique<BMessage>(BZR_MENUITEM_SELECTED));
    item->SetMarked(true);
    extractMenu->AddItem(std::move(item));

    item = std::make_unique<BMenuItem>(kDirExtract, std::make_unique<BMessage>(BZR_MENUITEM_SELECTED));
    item->SetMarked(true);
    extractMenu->AddItem(std::move(item));

    item = std::make_unique<BMenuItem>(kNoOverwrite, std::make_unique<BMessage>(BZR_MENUITEM_SELECTED));
    item->SetMarked(false);
    extractMenu->AddItem(std::move(item));

    item = std::make_unique<BMenuItem>(kUpdate, std::make_unique<BMessage>(BZR_MENUITEM_SELECTED));
    item->SetMarked(false);
    extractMenu->AddItem(std::move(item));

    item = std::make_unique<BMenuItem>(kUpdateOnly, std::make_unique<BMessage>(BZR_MENUITEM_SELECTED));
    item->SetMarked(false);
    extractMenu->AddItem(std::move(item));

    // Add sub-menus to settings menu
    m_settingsMenu->AddItem(std::move(ratioMenu));
    m_settingsMenu->AddItem(std::move(addMenu));
    m_settingsMenu->AddItem(std::move(extractMenu));
}



// NewGUI port: in place of the add-on's load_archiver() (see Archivers.cpp)
Archiver* NewZipArchiver()
{
    return new ZipArchiver();
}

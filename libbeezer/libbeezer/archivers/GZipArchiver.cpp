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

#include <libbeezer/archivers/GZipArchiver.hpp>
#include <libbeezer/archivers/GZipStrings.hpp>
#include <libbeezer/ArchiveEntry.hpp>
#include <libbeezer/AppUtils.hpp>








GZipArchiver::GZipArchiver()
    : TarArchiver(true)
{
    // The list of supported mimetypes by this add-on, note the first (index 0) mime-type
    // in the list will be the one that will be used while creating files using this add-on
    m_tarArk = true;
    m_mimeList.AddItem(strdup("application/x-gzip"));
    m_mimeList.AddItem(strdup("application/x-gunzip"));
    m_mimeList.AddItem(strdup("application/gzip"));
    m_mimeList.AddItem(strdup("application/gunzip"));
    SetArchiveType("gzip");
    SetArchiveExtension(".tar.gz");

    m_error = BZR_DONE;
    if (IsBinaryFound(m_gzipPath, BZR_ARK) == false)
    {
        m_error = BZR_BINARY_MISSING;
        return;
    }
}



status_t GZipArchiver::ReadOpen(FILE* fp)
{
    const uint16 len = B_PATH_NAME_LENGTH + 500;
    char lineString[len],
         sizeStr[len], methodStr[len], packedStr[len], ratioStr[len], dayStr[len],
         monthStr[len], hourStr[len], minuteStr[len], dateStr[80], crcStr[len],
         pathStr[len];
    // NewGUI port: every field as long as a line, so that no field of a line overruns its buffer
    // (Haiku's fixed sizes were overrun by a long name or size), and empty when sscanf() does not
    // reach it

    // Skip first header line
    if (fgets(lineString, len, fp) == NULL)
        return BZR_DONE;

    while (fgets(lineString, len, fp))
    {
        StripNewline(lineString);

        ClearFields({sizeStr, methodStr, packedStr, ratioStr, dayStr, monthStr, hourStr, minuteStr, crcStr,
                    pathStr});
        sscanf(lineString,
               "%[^ ] %[^ ] %[^ ] %[^ ] %[0-9]:%[0-9] %[0-9] %[0-9] %[^ ]%[^\n]",
               methodStr, crcStr, monthStr, dayStr, hourStr, minuteStr, packedStr, sizeStr, ratioStr,
               pathStr);

        BString pathString = pathStr;
        pathString.Remove(0, 1);

        // Ugly cruft -- gzip does NOT report the file time of the compressed file correctly - no year
        // hard-to-read output format etc, so we take the last modified time of the archive as the modified
        // time of the file inside it - this should be accurate
        time_t modTime;
        tm mod_tm;
        BEntry archiveEntry(m_archivePath.Path(), true);
        archiveEntry.GetModificationTime(&modTime);
        localtime_r(&modTime, &mod_tm);
        FormatDate(dateStr, 60, &mod_tm);

        // Check to see if last char of pathStr = '/' add it as folder, else as a file
        int32 pathLength = pathString.Length() - 1;
        if (pathLength >= 0 && pathString[pathLength] == '/')
        {
            m_entriesList.AddItem(new ArchiveEntry(true, pathString.String(), sizeStr, packedStr, dateStr,
                                                   modTime, methodStr, crcStr));
        }
        else
        {
            m_entriesList.AddItem(new ArchiveEntry(false, pathString.String(), sizeStr, packedStr, dateStr,
                                                   modTime, methodStr, crcStr));
        }
    }

    return BZR_DONE;
}



status_t GZipArchiver::Open(entry_ref* ref, BMessage* fileList)
{
    m_archiveRef = *ref;
    m_archivePath.SetTo(ref);

    BString destPath = InitTarFilePath(ref->name);
    // NewGUI port: the program's output goes into the file directly; Haiku's version ran
    // "/bin/sh -c" with the paths in quotes, which a quote or $(...) in a name turned into
    // other commands
    m_pipeMgr.FlushArgs();
    m_pipeMgr << m_gzipPath << "-c" << "-d" << m_archivePath.Path();
    m_pipeMgr.SetOutputFile(m_tarFilePath);
    m_pipeMgr.Pipe();

    // Now check if its a pure GZip file or a .tar.gz
    // NewGUI port: Haiku's version let update_mime_info() sniff the type; on Linux the
    // archiver looks for tar's magic itself
    char mimeBuf[B_MIME_TYPE_LENGTH];
    strcpy(mimeBuf, TarArchiver::IsTarFile(destPath.String()) ? "application/x-tar" : "");

    // 0.08 -- Check if extension is ".tar"
    bool isTarExtension = false;
    BString extensionStr = destPath.String();
    int32 found = extensionStr.IFindLast(".tar");
    if (found == extensionStr.Length() - 4)
        isTarExtension = true;

    m_tarArk = false;
    if (strcmp(mimeBuf, "application/tar") == 0 || strcmp(mimeBuf, "application/x-tar") == 0 ||
            isTarExtension == true)
    {
        m_tarArk = true;
        BEntry destEntry(destPath.String(), false);
        entry_ref destRef;
        destEntry.GetRef(&destRef);
        status_t exitCode = TarArchiver::Open(&destRef, fileList);

        // Reset these as TarArchiver's Open() would have changed them
        m_archivePath.SetTo(ref);
        strcpy(m_arkFilePath, m_archivePath.Path());
        m_archiveRef = *ref;
        return exitCode;
    }
    else        // its a pure GZip
    {
        m_pipeMgr.FlushArgs();
        m_pipeMgr << m_gzipPath << "-lv" << m_archivePath.Leaf();

        FILE* out, *err;
        int outdes[2], errdes[2];

        BPath parentPath;
        m_archivePath.GetParent(&parentPath);
        m_pipeMgr.SetWorkingDirectory(parentPath.Path());
        thread_id tid = m_pipeMgr.Pipe(outdes, errdes);

        if (tid == B_ERROR || tid == B_NO_MEMORY)
            return B_ERROR;        // Handle unloadable error here

        resume_thread(tid);

        close(errdes[1]);
        close(outdes[1]);

        // As in Haiku's version, opening succeeds whatever the program said
        out = fdopen(outdes[0], "r");
        (void)ReadOpen(out);

        fclose(out);

        err = fdopen(errdes[0], "r");
        (void)Archiver::ReadErrStream(err, NULL);
        fclose(err);
    }


    return BZR_DONE;
}



status_t GZipArchiver::Extract(entry_ref* refToDir, BMessage* message, BMessenger* progress,
                               volatile bool* cancel)
{
    if (m_tarArk == false)
    {
        BPath destPath(refToDir);
        if (strcmp(destPath.Path(), TempDirectoryPath()) == 0)
            return BZR_DONE;        // as we already have unpacked it in temp, don't repeat
        else
        {
            BString destFilePath = destPath.Path();
            destFilePath << '/' << OutputFileName(m_archivePath.Leaf());

            // NewGUI port: the program's output goes into the file directly; Haiku's version ran
            // "/bin/sh -c" with the paths in quotes, which a quote or $(...) in a name turned into
            // other commands
            m_pipeMgr.FlushArgs();
            m_pipeMgr << m_gzipPath << "-c" << "-d" << m_archivePath.Path();
            m_pipeMgr.SetOutputFile(destFilePath.String());
            m_pipeMgr.Pipe();

            if (progress)
                SendProgressMessage(progress);

            return BZR_DONE;
        }
    }
    else
    {
        m_archivePath = m_tarFilePath;
        status_t exitCode = TarArchiver::Extract(refToDir, message, progress, cancel);
        m_archivePath = m_arkFilePath;
        return exitCode;
    }
}



status_t GZipArchiver::Test(char*& outputStr, BMessenger* progress, volatile bool* /*cancel*/)
{
    // Setup the archive testing process
    BEntry archiveEntry(m_archivePath.Path(), true);
    if (archiveEntry.Exists() == false)
    {
        outputStr = NULL;
        return BZR_ARCHIVE_PATH_INIT_ERROR;
    }

    m_pipeMgr.FlushArgs();
    m_pipeMgr << m_gzipPath << "-t" << m_archivePath.Path();

    FILE* err;
    int outdes[2], errdes[2];
    thread_id tid = m_pipeMgr.Pipe(outdes, errdes);

    if (tid == B_ERROR || tid == B_NO_MEMORY)
    {
        outputStr = NULL;        // Handle unzip unloadable error here
        return B_ERROR;
    }

    resume_thread(tid);

    BString errorString;
    close(outdes[1]);
    close(errdes[1]);
    err = fdopen(errdes[0], "r");
    Archiver::ReadStream(err, errorString);
    close(outdes[0]);
    fclose(err);

    status_t exitCode = BZR_DONE;
    if (errorString.Length() > 0)
    {
        exitCode = BZR_ERRSTREAM_FOUND;
        outputStr = new char[errorString.Length() + 1];
        strcpy(outputStr, errorString.String());
    }

    SendProgressMessage(progress);
    return exitCode;
}



status_t GZipArchiver::Add(bool createMode, const char* relativePath, BMessage* message, BMessage* addedPaths,
                           BMessenger* progress, volatile bool* cancel)
{
    if (m_tarArk == true)
    {
        m_archivePath = m_tarFilePath;
        status_t exitCode = TarArchiver::Add(createMode, relativePath, message, addedPaths, progress, cancel);
        m_archivePath = m_arkFilePath;

        CompressFromTemp();
        return exitCode;
    }
    else
        return BZR_NOT_SUPPORTED;
}



status_t GZipArchiver::Delete(char*& outputStr, BMessage* message, BMessenger* progress,
                              volatile bool* cancel)
{
    if (m_tarArk == true)
    {
        m_archivePath = m_tarFilePath;
        status_t exitCode = TarArchiver::Delete(outputStr, message, progress, cancel);
        m_archivePath = m_arkFilePath;

        CompressFromTemp();
        return exitCode;
    }
    else
        return BZR_NOT_SUPPORTED;
}



status_t GZipArchiver::Create(BPath* archivePath, const char* relPath, BMessage* fileList, BMessage* addedPaths,
                              BMessenger* progress, volatile bool* cancel)
{
    // true=>normalize path, which means everything otherthan the leaf must exist,
    // meaning we have everything ready and only need to create the leaf (by add)
    m_archivePath.SetTo(archivePath->Path(), NULL, true);

    // We only support creation of .tar.gz not pure .gz
    m_tarArk = true;
    strcpy(m_arkFilePath, m_archivePath.Path());
    InitTarFilePath((char*)archivePath->Leaf());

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



bool GZipArchiver::NeedsTempDirectory() const
{
    return true;
}



void GZipArchiver::BuildDefaultMenu()
{
    SetSettingsMenu(std::make_unique<BMenu>(m_typeStr));

    // Build the compression-level sub-menu
    auto ratioMenu = std::make_unique<BMenu>(kCompressionLevel);
    ratioMenu->SetRadioMode(true);

    ratioMenu->AddItem(std::make_unique<BMenuItem>(kLevel1, nullptr));
    ratioMenu->AddItem(std::make_unique<BMenuItem>(kLevel2, nullptr));
    ratioMenu->AddItem(std::make_unique<BMenuItem>(kLevel3, nullptr));
    ratioMenu->AddItem(std::make_unique<BMenuItem>(kLevel4, nullptr));
    ratioMenu->AddItem(std::make_unique<BMenuItem>(kLevel5, nullptr));
    ratioMenu->AddItem(std::make_unique<BMenuItem>(kLevel6, nullptr));
    ratioMenu->AddItem(std::make_unique<BMenuItem>(kLevel7, nullptr));
    ratioMenu->AddItem(std::make_unique<BMenuItem>(kLevel8, nullptr));
    ratioMenu->AddItem(std::make_unique<BMenuItem>(kLevel9, nullptr));

    ratioMenu->FindItem(kLevel6)->SetMarked(true);

    // Add sub-menus to settings menu
    m_settingsMenu->AddItem(std::move(ratioMenu));
}



BString GZipArchiver::OutputFileName(const char* fullFileName) const
{
    // Given a full filename (with extension) this function removes
    // if the filename ends with one of the extensions in extns[], otherwise it returns the full filename
    BString outputFileName = fullFileName;

    int8 extnsCount = 2;
    const char* extns[] = { ".gz", ".Z" };

    int32 found = -1;
    for (int32 i = 0; i < extnsCount && found <= 0; i++)
        found = outputFileName.IFindLast(extns[i]);

    if (found > 0)
        outputFileName.Truncate(found);

    else if (int32 tarFound = outputFileName.IFindLast(".tgz"); tarFound > 0)     // special case
    {
        outputFileName.Truncate(tarFound);
        outputFileName += ".tar";
    }

    return outputFileName;
}



BList GZipArchiver::HiddenColumns(BList* columns) const
{
    if (m_tarArk == true)
        return TarArchiver::HiddenColumns(columns);
    else
    {
        BList noHiddenColumns;
        return noHiddenColumns;
    }
}



void GZipArchiver::CompressFromTemp()
{
    // Get the compression ratio from the settings menu
    char level[16];
    BMenu* ratioMenu = m_settingsMenu->FindItem(kLevel1)->Menu();
    sprintf(level, "-%d", 1 + (int)ratioMenu->FindMarkedIndex());

    // Re-compress file, from .tar in temp to gzip
    // NewGUI port: the program's output goes into the file directly; Haiku's version ran
    // "/bin/sh -c" with the paths in quotes, which a quote or $(...) in a name turned into
    // other commands
    m_pipeMgr.FlushArgs();
    m_pipeMgr << m_gzipPath << "-c" << level << m_tarFilePath;
    m_pipeMgr.SetOutputFile(m_archivePath.Path());
    m_pipeMgr.Pipe();
}



BString GZipArchiver::InitTarFilePath(char* leaf)
{
    BString destPath = TempDirectoryPath();
    destPath << "/" << OutputFileName(leaf);
    strcpy(m_tarFilePath, destPath.String());
    return destPath;
}



void GZipArchiver::SendProgressMessage(BMessenger* progress) const
{
    // the bar moves one step, without a text
    if (progress == NULL)
        return;

    BMessage updateMessage(BZR_UPDATE_PROGRESS), reply('DUMB');
    (void)updateMessage.AddFloat("delta", 1.0f);
    (void)progress->SendMessage(updateMessage, &reply);
}



bool GZipArchiver::CanAddFiles() const
{
    if (m_tarArk == false)
        return false;
    else
        return TarArchiver::CanAddFiles();
}



// NewGUI port: in place of the add-on's load_archiver() (see Archivers.cpp)
Archiver* NewGZipArchiver()
{
    return new GZipArchiver();
}

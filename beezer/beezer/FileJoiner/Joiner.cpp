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

#include <Directory.h>
#include <Entry.h>
#include <File.h>
#include <Node.h>
#include <OS.h>
#include <fs_attr.h>

#include <libngui/Message.hpp>
#include <libngui/Messenger.hpp>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <algorithm>
#include <memory>

#include <beezer/FileJoiner/Joiner.hpp>
#include <libbeezer/Shared.hpp>



std::vector<std::string> ChunkPaths(const char* firstChunkPathStr, const char* separator, BString* baseNameOut)
{
    // The first piece's name is "<base><separator><number>"; the next ones count up with as many
    // digits, as long as they are there
    std::vector<std::string> paths;
    BString firstChunkPath = firstChunkPathStr;
    int32 index = firstChunkPath.FindLast('/');
    int32 index2 = firstChunkPath.FindLast(separator);
    if (separator[0] == '\0' || index2 <= 0 || index2 < index)
        return paths;

    BString dirString;
    firstChunkPath.CopyInto(dirString, 0, index);
    BString baseName;
    firstChunkPath.CopyInto(baseName, index + 1, index2 - 1 - index);
    BString numberString;
    firstChunkPath.CopyInto(numberString, index2 + static_cast<int32>(strlen(separator)), firstChunkPath.Length() - index2);
    if (baseNameOut != NULL)
        *baseNameOut = baseName;

    int width = numberString.Length();
    int start = atoi(numberString.String());     // start from the number they choose eg 2 or 3
    BDirectory dir(dirString.String());
    for (int number = start;; number++)
    {
        BString curFileName;
        curFileName.SetToFormat("%s%s%0*d", baseName.String(), separator, width, number);
        BEntry chunkEntry;
        if (dir.FindEntry(curFileName.String(), &chunkEntry, false) != B_OK)
            break;
        BString path = dirString;
        path << "/" << curFileName;
        paths.push_back(path.String());
    }
    return paths;
}



status_t JoinFile(const char* firstChunkPathStr, const char* outputDir, const char* separator,
                  BMessenger* progress, volatile bool* cancel)
{
    BString baseName;
    std::vector<std::string> chunks = ChunkPaths(firstChunkPathStr, separator, &baseName);
    if (chunks.empty())
        return BZR_ERROR;

    // Initialize output file
    BString outputFilePath = outputDir;
    outputFilePath << "/" << baseName;
    BFile destFile;
    if (destFile.SetTo(outputFilePath.String(), B_WRITE_ONLY | B_CREATE_FILE | B_ERASE_FILE) != B_OK)
        return BZR_ERROR;

    // Determine buffer size used for copying file -- this is not inside the loop because all
    // files being joined are of the same size
    struct stat srcStat;
    BFile firstChunk(firstChunkPathStr, B_READ_ONLY);
    firstChunk.GetStat(&srcStat);
    const size_t kMinBufferSize = 1024UL * 128UL;
    const size_t kMaxBufferSize = 1024UL * 1024UL;
    size_t bufSize = kMinBufferSize;
    if ((off_t)bufSize < srcStat.st_size)
    {
        // File is bigger than buffer size; find an optimal buffer size for copying
        system_info sysInfo;
        get_system_info(&sysInfo);
        size_t freeSize = static_cast<size_t>((sysInfo.max_pages - sysInfo.used_pages) * B_PAGE_SIZE);
        bufSize = freeSize / 4;                      // take 1/4 of RAM max
        bufSize -= bufSize % (16UL * 1024UL);           // Round to 16 KB boundaries
        bufSize = std::clamp(bufSize, kMinBufferSize, kMaxBufferSize);
    }

    // NewGUI port: the pieces are read from their own folder (Haiku's version looked for all but the
    // first in the output folder), the buffer is freed on every way out
    std::unique_ptr<char[]> buffer(new char[bufSize]);
    off_t writePosition = 0;
    for (const std::string& chunkPath : chunks)
    {
        BFile srcFile(chunkPath.c_str(), B_READ_ONLY);
        if (srcFile.InitCheck() != B_OK)
            return BZR_ERROR;

        BString chunkName = chunkPath.substr(chunkPath.rfind('/') + 1).c_str();
        for (;;)
        {
            if (cancel && *cancel == true)
            {
                destFile.Unset();
                BEntry(outputFilePath.String()).Remove();
                return BZR_CANCEL;
            }

            ssize_t bytes = srcFile.Read(buffer.get(), bufSize);
            if (bytes <= 0)
                break;

            ssize_t result = destFile.WriteAt(writePosition, buffer.get(), (size_t)bytes);
            if (progress)
            {
                BMessage updateMessage(BZR_UPDATE_PROGRESS), reply('DUMB');
                (void)updateMessage.AddString("text", chunkName.String());
                (void)updateMessage.AddFloat("delta", (float)result);
                (void)progress->SendMessage(updateMessage, &reply);
            }

            if (result != bytes)
                return BZR_ERROR;
            writePosition += bytes;
        }
    }

    // Copy attributes from first chunk to joint file
    JoinCopyAttributes(&firstChunk, &destFile, buffer.get(), bufSize);
    destFile.Unset();
    return BZR_DONE;
}



void JoinCopyAttributes(BNode* srcNode, BNode* destNode, void* buffer, size_t bufSize)
{
    srcNode->RewindAttrs();
    char name[256];
    while (srcNode->GetNextAttrName(name) == B_OK)
    {
        attr_info info;
        if (srcNode->GetAttrInfo(name, &info) != B_OK)
            continue;

        ssize_t bytes;
        ssize_t numToRead = (ssize_t)info.size;
        for (off_t offset = 0; numToRead > 0; offset += bytes)
        {
            size_t chunkSize = (size_t)numToRead;
            if (chunkSize > bufSize)
                chunkSize = bufSize;

            bytes = srcNode->ReadAttr(name, info.type, offset, buffer, chunkSize);
            if (bytes <= 0)
                break;

            destNode->WriteAttr(name, info.type, offset, buffer, (size_t)bytes);
            numToRead -= bytes;
        }
    }
}



void FindChunks(const char* firstChunkPathStr, const char* separator, int32& fileCount, off_t& totalSize,
                volatile bool* cancel)
{
    for (const std::string& path : ChunkPaths(firstChunkPathStr, separator))
    {
        if (cancel && *cancel == true)
            break;

        off_t size = 0;
        BEntry(path.c_str()).GetSize(&size);
        fileCount++;
        totalSize += size;
    }
}

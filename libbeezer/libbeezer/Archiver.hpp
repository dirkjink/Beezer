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

#ifndef _ARCHIVER_H
#define _ARCHIVER_H

#include <libbeezer/export.hpp>

#include <List.h>
#include <Entry.h>
#include <Path.h>
#include <String.h>

#include <libngui/Message.hpp>

#include <stdio.h>
#include <time.h>

#include <initializer_list>
#include <memory>
#include <vector>

#include <libbeezer/NewGUI.hpp>
#include <libbeezer/PipeMgr.hpp>
#include <libbeezer/Shared.hpp>

class HashTable;
class HashEntry;

// NewGUI port: the archivers are linked into Beezer (see Archivers.h) instead
// of being add-ons with load_archiver(); messages, menus and bitmaps are
// NewGUI's.

class LIBBEEZER_EXPORT Archiver
{
    public:
        Archiver();
        virtual ~Archiver();

        // Some must-call functions from the main app (to pass us some info)
        void                SetSettingsDirectoryPath(const char* path);
        // The icons in the order of the main app's icon list: folder, binary, html, text,
        // source, audio, archive, package, pdf, image
        void                SetIconList(const std::vector<std::shared_ptr<const BBitmap>>& list);
        void                SetFoldingLevel(int8 level);

        status_t            InitCheck() const;
        HashTable*          Table() const;
        BList*              MimeTypeList() const;
        BMessage*           ErrorMessage() const;
        void                GetListFromArchive(BList& fileList, BList& folderList) const;
        void                SetArchiveType(const char* type);
        const char*         ArchiveType() const;
        void                SetArchiveExtension(const char* extension);
        const char*         ArchiveExtension() const;
        void                GetLists(BList*& fileList, BList*& folderList) const;
        void                FillLists(BList* fileList = NULL, BList* dirList = NULL);
        BMenu*              SettingsMenu() const;
        void                SetSettingsMenu(std::unique_ptr<BMenu> menu);
        // The archiver owns its settings menu until the window takes it into a menu of its
        // own (a menu owns its submenus); SettingsMenu() stays valid after that
        std::unique_ptr<BMenu> ReleaseSettingsMenu();
        void                SaveSettingsMenu();
        void                LoadSettingsMenu();
        // Which items of the settings menu are marked (NewGUI port: the windows keep them in the
        // archive's attribute, where Haiku's version kept the archived menu)
        void                GetSettingsState(BMessage& state) const;
        void                SetSettingsState(const BMessage& state);
        void                SetTempDirectoryPath(const char* path);
        const char*         TempDirectoryPath() const;
        void                SetPassword(const char* password);
        BString             Password() const;

        // Optionally-overridable functions
        virtual void        BuildDefaultMenu();
        virtual BList        HiddenColumns(BList* columnList) const;
        virtual bool        SupportsComment() const;
        virtual bool        SupportsFolderEntity() const;
        virtual bool        CanReplaceFiles() const;
        virtual bool        CanPartiallyOpen() const;
        virtual bool        CanDeleteFiles() const;
        virtual bool        CanAddEmptyFolders() const;
        virtual bool        CanAddFiles() const;
        // NewGUI port: whether the archiver can make new archives (rar cannot, lha not with
        // lhasa); only those are offered for creating
        virtual bool        CanCreateArchives() const;
        virtual bool        SupportsPassword() const;
        virtual bool        PasswordRequired() const;
        virtual bool        NeedsTempDirectory() const;
        virtual status_t     GetComment(char*& commentStr);
        virtual status_t     SetComment(char* commentStr, const char* tempDirPath);

        // Helper functions
        virtual status_t     ReadErrStream(FILE* fp, const char* escapeLine = NULL);
        virtual void        ReadStream(FILE* fp, BString& str) const;
        // NewGUI port: removes the line break that ends a line fgets() read, if there is one
        // (Haiku's readers cut the last character whatever it was, before the start of an empty
        // line too)
        static void         StripNewline(char* line);
        // NewGUI port: empties the fields a reader fills with sscanf(), so that a field the line does
        // not reach is empty (Haiku's readers kept what was there, or nothing initialized)
        static void         ClearFields(std::initializer_list<char*> fields);
        // NewGUI port: the text from offset on, or "" if the text is shorter (Haiku's readers skipped
        // a prefix of fixed length whether the line had it or not)
        static const char*  TextAfter(const char* text, size_t offset);
        bool                IsBinaryFound(char* path, const char* binaryFileName) const;

        // Abstract functions
        virtual status_t     Open(entry_ref* ref, BMessage* fileList = NULL) = 0;
        virtual status_t     Test(char*& output, BMessenger* progressMsngr, volatile bool* cancel) = 0;
        virtual status_t     Create(BPath* archivePath, const char* relativePath, BMessage* fileList,
                                    BMessage* addedPaths, BMessenger* progressMsngr, volatile bool* cancel) = 0;
        virtual status_t     Add(bool craeteMode, const char* relativePath, BMessage* fileList,
                                 BMessage* addedPaths, BMessenger* progressMsngr, volatile bool* cancel) = 0;
        virtual status_t     Delete(char*& output, BMessage* files, BMessenger* progress, volatile bool* cancel) = 0;
        virtual status_t     Extract(entry_ref* destDir, BMessage* fileList, BMessenger* progressMsngr,
                                     volatile bool* cancel) = 0;

    protected:
        // Protected functions
        void                TerminateThread(thread_id tid) const;
        void                WaitReadingAway(thread_id tid, int* outdes) const;
        void                FormatDate(char* dateStr, size_t bufSize, struct tm* timeStruct);
        void                MakeTime(struct tm* timeStruct, time_t* timeValue, const char* day, const char* month,
                                     const char* year, const char* hour, const char* min, const char* sec);
        bool                IsMarked(const char* label) const;
        void                SendProgress(BMessenger* progress, const char* text,
                                         const char* error = NULL) const;
        int32               CountPaths(BMessage* message) const;
        const char*         PathAt(BMessage* message, int32 index) const;

        // Protected members
        const char*         m_typeStr,
              *m_extensionStr,
              *m_settingsLangStr,
              *m_settingsDirectoryPath,
              *m_tempDirPath;
        bool                m_passwordRequired;
        BList               m_entriesList,
                            m_mimeList;
        status_t            m_error;
        entry_ref           m_archiveRef;
        BPath               m_archivePath;
        BMessage            m_errorDetails;
        BMenu*              m_settingsMenu;
        PipeMgr             m_pipeMgr;

    private:
        // Private functions
        static int          CompareHashEntries(const void* a, const void* b);
        void                AddDirPathToTable(BList* dirList, const char* path);
        HashEntry*          AddFilePathToTable(BList* fileList, const char* path);
        void                ResetCache();
        std::shared_ptr<const BBitmap> BitmapForExtension(const char* str) const;
        void                MarkSettingsItem(const char* label, bool marked);

        // Private members
        HashTable*          m_hashTable;
        BString             m_password;
        const char*         m_cachedPath;
        BList               m_fileList,
                            m_folderList;
        std::shared_ptr<const BBitmap> m_folderBmp,
                            m_binaryBmp,
                            m_htmlBmp,
                            m_textBmp,
                            m_sourceBmp,
                            m_audioBmp,
                            m_archiveBmp,
                            m_packageBmp,
                            m_pdfBmp,
                            m_imageBmp;
        std::unique_ptr<BMenu> m_ownedSettingsMenu;
        int8                m_foldingLevel;
};

#endif /* _ARCHIVER_H */

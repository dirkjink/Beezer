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

/*!
	\brief The base class of the archivers: one archive format, through the
	system's programs for it.

	An archiver runs the archive programs (zip, tar, 7za …) with PipeMgr and
	reads their output: Open() lists the archive into ArchiveEntry objects,
	FillLists() makes the rows of the archive's list from them, and Test(),
	Extract(), Add(), Delete() and Create() do what the window asks. Archivers
	are made by ArchiverForType() and ArchiverForMime() (Archivers.hpp); the
	constructor of a derived class sets InitCheck() to BZR_BINARY_MISSING if
	the programs are not installed.

	The operations return BZR_DONE, or another code of Shared.hpp
	(BZR_CANCEL_ARCHIVER, BZR_ERRSTREAM_FOUND with ErrorMessage() …), or
	B_ERROR if the program could not be started. Those that take a
	BMessenger report each file to it (BZR_UPDATE_PROGRESS) and stop when
	\a cancel becomes true; without a messenger they run quietly.
*/
class LIBBEEZER_EXPORT Archiver
{
    public:
        Archiver();
        virtual ~Archiver();

        //! The directory the settings of the archivers are saved in (SaveSettingsMenu()).
        void                SetSettingsDirectoryPath(const char* path);
        //! The icons of the rows, in the order of the main app's icon list: folder, binary, html,
        //! text, source, audio, archive, package, pdf, image. A missing one is NULL.
        void                SetIconList(const std::vector<std::shared_ptr<const BBitmap>>& list);
        //! Which folders FillLists() opens: 0 none, 1 the top level, 2 two levels, 3 all.
        void                SetFoldingLevel(int8 level);

        //! BZR_DONE if the archiver can work, BZR_BINARY_MISSING if a program it needs is not
        //! installed, BZR_OPTIONAL_BINARY_MISSING if one it can do without is missing.
        status_t            InitCheck() const;
        //! The paths of the archive, made by FillLists(); NULL before.
        HashTable*          Table() const;
        //! The MIME types of the format (strings).
        BList*              MimeTypeList() const;
        //! The details of the last error: the program's error output in the field kErrorString.
        BMessage*           ErrorMessage() const;
        //! Sets the name of the format ("zip").
        void                SetArchiveType(const char* type);
        //! The name of the format ("zip").
        const char*         ArchiveType() const;
        //! Sets the extension of new archives (".zip").
        void                SetArchiveExtension(const char* extension);
        //! The extension of new archives (".zip").
        const char*         ArchiveExtension() const;
        //! All file and folder entries (HashEntry) FillLists() has made, owned by the archiver.
        void                GetLists(BList*& fileList, BList*& folderList) const;
        //! Turns the entries Open() read into rows (ListEntry) and adds them to Table(); the
        //! HashEntry objects of the new files and folders are also added to \a fileList and
        //! \a dirList, if given. An archiver that cannot open partially starts afresh.
        void                FillLists(BList* fileList = NULL, BList* dirList = NULL);
        //! The menu of the format's settings, or NULL for none.
        BMenu*              SettingsMenu() const;
        //! Takes \a menu as the menu of the format's settings.
        void                SetSettingsMenu(std::unique_ptr<BMenu> menu);
        //! The archiver owns its settings menu until the window takes it into a menu of its
        //! own (a menu owns its submenus); SettingsMenu() stays valid after that.
        std::unique_ptr<BMenu> ReleaseSettingsMenu();
        //! Saves which items of the settings menu are marked, in the settings directory.
        void                SaveSettingsMenu();
        //! Builds the default settings menu (BuildDefaultMenu()) and marks its items as saved.
        void                LoadSettingsMenu();
        //! Which items of the settings menu are marked, by label (NewGUI port: the windows keep
        //! them in the archive's attribute, where Haiku's version kept the archived menu).
        void                GetSettingsState(BMessage& state) const;
        //! Marks the items of the settings menu as \a state says (see GetSettingsState()).
        void                SetSettingsState(const BMessage& state);
        //! The temporary directory, for archivers that need one (NeedsTempDirectory()).
        void                SetTempDirectoryPath(const char* path);
        //! The temporary directory, or NULL.
        const char*         TempDirectoryPath() const;
        //! The password for the next operations (SupportsPassword()).
        void                SetPassword(const char* password);
        //! The password set with SetPassword().
        BString             Password() const;

        //! Builds the settings menu of the format; the base class has none.
        virtual void        BuildDefaultMenu();
        //! The columns the format has no data for, as indices of ListEntryField; none by default.
        virtual BList       HiddenColumns(BList* columnList) const;
        //! Whether the format has an archive comment (GetComment(), SetComment()); false by default.
        virtual bool        SupportsComment() const;
        //! Whether the program deletes a folder by its name; otherwise it gets "folder/*".
        virtual bool        SupportsFolderEntity() const;
        //! Whether adding a file of a name the archive has replaces it.
        virtual bool        CanReplaceFiles() const;
        //! Whether FillLists() can add to the lists, or must start afresh after an Add().
        virtual bool        CanPartiallyOpen() const;
        //! Whether the archiver can delete files from an archive.
        virtual bool        CanDeleteFiles() const;
        //! Whether the archiver can add empty folders.
        virtual bool        CanAddEmptyFolders() const;
        //! Whether the archiver can add files to an archive.
        virtual bool        CanAddFiles() const;
        //! Whether the archiver can make new archives (rar cannot, lha not with lhasa); only those
        //! are offered for creating.
        virtual bool        CanCreateArchives() const;
        //! Whether the format can encrypt with a password; false by default.
        virtual bool        SupportsPassword() const;
        //! Whether Open() found the archive encrypted.
        virtual bool        PasswordRequired() const;
        //! Whether the archiver works in a temporary directory (SetTempDirectoryPath()).
        virtual bool        NeedsTempDirectory() const;
        //! Reads the archive comment into \a commentStr (new[], the caller deletes it; NULL for
        //! none).
        virtual status_t    GetComment(char*& commentStr);
        //! Writes \a commentStr as the archive comment, with a file in \a tempDirPath.
        virtual status_t    SetComment(char* commentStr, const char* tempDirPath);

        //! Reads the program's error output \a fp: BZR_DONE if it is empty or holds
        //! \a escapeLine, otherwise BZR_ERRSTREAM_FOUND with the text in ErrorMessage().
        virtual status_t    ReadErrStream(FILE* fp, const char* escapeLine = NULL);
        //! Appends all of \a fp up to its end to \a str.
        virtual void        ReadStream(FILE* fp, BString& str) const;
        //! Removes the line break that ends a line fgets() read, if there is one (Haiku's readers
        //! cut the last character whatever it was, before the start of an empty line too).
        static void         StripNewline(char* line);
        //! Empties the fields a reader fills with sscanf(), so that a field the line does not
        //! reach is empty (Haiku's readers kept what was there, or nothing initialized).
        static void         ClearFields(std::initializer_list<char*> fields);
        //! The text from \a offset on, or "" if the text is shorter (Haiku's readers skipped a
        //! prefix of fixed length whether the line had it or not).
        static const char*  TextAfter(const char* text, size_t offset);
        //! Whether the program \a binaryFileName is in a directory of \c PATH; its path is
        //! copied to \a path (B_PATH_NAME_LENGTH bytes), or "" if not.
        bool                IsBinaryFound(char* path, const char* binaryFileName) const;

        //! Lists the archive \a ref into the entries FillLists() takes; only the paths in the
        //! field kPath of \a fileList, if given.
        virtual status_t    Open(entry_ref* ref, BMessage* fileList = NULL) = 0;
        //! Tests the archive; \a output receives the program's report (new[], the caller deletes
        //! it).
        virtual status_t    Test(char*& output, BMessenger* progressMsngr, volatile bool* cancel) = 0;
        //! Creates the archive \a archivePath with the files of \a fileList (field kPath,
        //! relative to \a relativePath); the paths added go into \a addedPaths.
        virtual status_t    Create(BPath* archivePath, const char* relativePath, BMessage* fileList,
                                   BMessage* addedPaths, BMessenger* progressMsngr, volatile bool* cancel) = 0;
        //! Adds the files of \a fileList (field kPath, relative to \a relativePath) to the
        //! archive; the paths added go into \a addedPaths. \a createMode: the archive does not
        //! exist yet (Create()).
        virtual status_t    Add(bool createMode, const char* relativePath, BMessage* fileList,
                                BMessage* addedPaths, BMessenger* progressMsngr, volatile bool* cancel) = 0;
        //! Deletes the paths in the field kPath of \a files from the archive; \a output receives
        //! the program's output (new[], the caller deletes it).
        virtual status_t    Delete(char*& output, BMessage* files, BMessenger* progress, volatile bool* cancel) = 0;
        //! Extracts into \a destDir the paths in the field kPath of \a fileList, or everything
        //! without it. With a messenger, the folders and the overwrite settings of the menu count;
        //! without one (for viewing a file) the program runs quietly.
        virtual status_t    Extract(entry_ref* destDir, BMessage* fileList, BMessenger* progressMsngr,
                                    volatile bool* cancel) = 0;

    protected:
        //! Asks the program \a tid to end (SIGTERM), if it still runs.
        void                TerminateThread(thread_id tid) const;
        //! Waits for the program \a tid while another thread reads its output away, so that a
        //! program writing more than the pipe holds does not wait for a reader that waits for it;
        //! closes the write end and sets it to -1.
        void                WaitReadingAway(thread_id tid, int* outdes) const;
        //! Writes the date of \a timeStruct as the list shows it ("31/12/2026, 11:59 PM").
        void                FormatDate(char* dateStr, size_t bufSize, struct tm* timeStruct);
        //! Fills \a timeStruct and \a timeValue from the parts of a date in local time, as the
        //! listings print them (a year of two or four digits).
        void                MakeTime(struct tm* timeStruct, time_t* timeValue, const char* day, const char* month,
                                     const char* year, const char* hour, const char* min, const char* sec);
        //! Whether the item \a label of the settings menu is marked.
        bool                IsMarked(const char* label) const;
        //! Reports one file (\a text) to \a progress and waits for the reply; nothing without a
        //! messenger.
        void                SendProgress(BMessenger* progress, const char* text,
                                         const char* error = NULL) const;
        //! The number of paths in the field kPath of \a message: 0 without the field or message,
        //! -1 if the field holds something else.
        int32               CountPaths(BMessage* message) const;
        //! The path \a index of the field kPath, or NULL.
        const char*         PathAt(BMessage* message, int32 index) const;

        const char*         m_typeStr,                  //!< See ArchiveType().
              *m_extensionStr,                          //!< See ArchiveExtension().
              *m_settingsDirectoryPath,                 //!< See SetSettingsDirectoryPath().
              *m_tempDirPath;                           //!< See TempDirectoryPath().
        bool                m_passwordRequired;         //!< See PasswordRequired().
        BList               m_entriesList,              //!< The ArchiveEntry objects Open() read.
                            m_mimeList;                 //!< See MimeTypeList().
        status_t            m_error;                    //!< See InitCheck().
        entry_ref           m_archiveRef;               //!< The archive.
        BPath               m_archivePath;              //!< The path of the archive.
        BMessage            m_errorDetails;             //!< See ErrorMessage().
        BMenu*              m_settingsMenu;             //!< See SettingsMenu().
        PipeMgr             m_pipeMgr;                  //!< Runs the programs.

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

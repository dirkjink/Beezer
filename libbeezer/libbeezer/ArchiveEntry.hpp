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

#ifndef _ARCHIVE_ENTRY_H
#define _ARCHIVE_ENTRY_H

#include <libbeezer/export.hpp>

/*!
	\brief One file or folder as an archiver's reader read it from the
	archive program's listing.

	The readers add one per line to Archiver::m_entriesList; FillLists()
	turns them into the rows of the archive's list (ListEntry) and deletes
	them. The strings are owned (malloc()ed) and freed by the destructor.
*/
class LIBBEEZER_EXPORT ArchiveEntry
{
    public:
        //! An empty entry: every string NULL, not a folder.
        ArchiveEntry();
        //! An entry of the path \a pathStr in the archive: \a dir for a folder, the sizes as
        //! the program printed them, the date as shown and as \a timeValue, method and CRC
        //! (NULL for none). The name, the folder and the ratio follow from these.
        ArchiveEntry(bool dir, const char* pathStr, const char* sizeStr, const char* packedStr,
                     const char* dateStr, time_t timeValue, const char* methodStr, const char* crcStr);
        ~ArchiveEntry();

        //! Sets m_ratioStr from the size and the packed size ("37.5%"; "0.0%" when packing gained
        //! nothing).
        void              RecalculateRatio();

        bool              m_isDir;      //!< Whether it is a folder.
        time_t            m_timeValue;  //!< The time of the last change.
        char*             m_nameStr,    //!< The last component of the path.
                          *m_pathStr,   //!< The path in the archive.
                          *m_sizeStr,   //!< The size in bytes, as text.
                          *m_packedStr, //!< The packed size in bytes, as text.
                          *m_ratioStr,  //!< How much packing saved, as text ("37.5%").
                          *m_dateStr,   //!< The date, as shown.
                          *m_methodStr, //!< The packing method, or NULL.
                          *m_crcStr,    //!< The checksum, or NULL.
                          *m_dirStr;    //!< The folder of the entry with a trailing slash, or NULL at the top.
};

#endif /* _ARCHIVE_ENTRY_H */

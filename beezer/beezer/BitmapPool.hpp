/*
 * Copyright (c) 2011, Ramshankar (aka Teknomancer)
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

#ifndef _BITMAP_POOL_H
#define _BITMAP_POOL_H

#include <SupportDefs.h>

#include <filesystem>
#include <memory>
#include <vector>

#include <libbeezer/NewGUI.hpp>

// NewGUI port: the icons are SVGs, drawn by NewGUI's vector icon renderer. Beezer's own come
// from the directory SetIconDirectory() names (beezer/data/icons/beezer, converted from the
// Icon-O-Matic files in Icons/; Haiku's version had them as HVIF resources), the icons of file
// types from Haiku's set NewGUI knows (BIconUtils::GetTypeIcon()). The bitmaps are shared
// (std::shared_ptr) by everyone who shows them.

typedef std::shared_ptr<const BBitmap> SharedBitmap;

class BitmapPool
{
    public:
        BitmapPool();
        ~BitmapPool();

        static SharedBitmap LoadSystemVector(const char* mimestring, int width, int height);
        static SharedBitmap LoadAppVector(const char* resource, int width, int height);

        // Where Beezer's own icons are; by default "icons/beezer" in DataDirectory() of the
        // executable's directory
        static void         SetIconDirectory(const std::filesystem::path& directory);
        static std::filesystem::path IconDirectory();

        // Where the files Beezer loads are (icons/beezer, icons/haiku, images, docs) for an
        // executable in the given directory: beside it in the build tree, otherwise where the
        // installation puts them relative to it (BEEZER_DATA_FROM_PROGRAM, "../share/beezer"),
        // so an installed Beezer can be moved
        static std::filesystem::path DataDirectory(const std::filesystem::path& executableDirectory);

        std::vector<SharedBitmap> m_iconList;
        SharedBitmap        m_folderBmp,
                            m_executableBmp,
                            m_audioBmp,
                            m_htmlBmp,
                            m_textBmp,
                            m_archiveBmp,
                            m_packageBmp,
                            m_imageBmp,
                            m_pdfBmp,
                            m_sourceBmp,
                            m_tbarNewBmp,
                            m_tbarOpenBmp,
                            m_tbarOpenRecentBmp,
                            m_tbarPrefsBmp,
                            m_tbarToolsBmp,
                            m_tbarSearchDisabledBmp,
                            m_tbarSearchBmp,
                            m_tbarExtractDisabledBmp,
                            m_tbarExtractBmp,
                            m_tbarViewDisabledBmp,
                            m_tbarViewBmp,
                            m_tbarAddDisabledBmp,
                            m_tbarAddBmp,
                            m_tbarDeleteDisabledBmp,
                            m_tbarDeleteBmp,
                            m_smallAppIcon,
                            m_largeAppIcon;

    private:
        static int32        m_runCount;
};

extern BitmapPool* _glob_bitmap_pool;

#endif /* _BITMAP_POOL_H */

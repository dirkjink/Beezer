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

#include <Path.h>
#include <String.h>

#include <libngui/Font.hpp>
#include <libngui/GridLayout.hpp>
#include <libngui/LayoutBuilder.hpp>
#include <libngui/LayoutUtils.hpp>
#include <libngui/StatusBar.hpp>
#include <libngui/StringView.hpp>

#include <stdio.h>
#include <time.h>

#include <libbeezer/Archiver.hpp>
#include <beezer/ArkInfoWindow.hpp>
#include <beezer/BitmapPool.hpp>
#include <libbeezer/HashTable.hpp>
#include <beezer/LangStrings.hpp>
#include <libbeezer/ListEntry.hpp>
#include <beezer/LocalUtils.hpp>
#include <beezer/Preferences.hpp>
#include <beezer/PrefsFields.hpp>
#include <beezer/StaticBitmapView.hpp>
#include <beezer/UIConstants.hpp>



namespace {


// A label of the left column (right aligned) and its value
std::unique_ptr<BStringView> Label(const char* name, const char* text, bool rightAligned)
{
    auto view = std::make_unique<BStringView>(name, text);
    if (rightAligned)
        view->SetAlignment(BHorizontalAlignment::Right);
    view->SetExplicitMaxSize({kSizeUnlimited, kSizeUnset});
    return view;
}


} // namespace



ArkInfoWindow::ArkInfoWindow(const BMessenger& callerWindow, Archiver* archiver, const BEntry* entry)
    : BWindow(gfx::Rect{30, 30, 441, 281}, str(S_ARK_INFO_WINDOW_TITLE), BWindowLook::Floating,
              callerWindow.IsValid() ? BWindowFeel::ModalSubset : BWindowFeel::Normal,
              BWindowFlag::NotZoomable | BWindowFlag::AutoUpdateSizeLimits),
      m_entry(*entry),
      m_valid(false)
{
    if (callerWindow.IsValid())
        (void)AddToSubset(callerWindow);

    SharedBitmap infoBmp = BitmapPool::LoadAppVector("Img:ArchiveInfo", 32, 32);
    auto infoBmpView = std::make_unique<StaticBitmapView>(gfx::Rect{0, 0, 32, 32}, "ArkInfoWindow:iconView", infoBmp);

    // Add the file name string view (align it vertically with the icon view)
    auto fileNameStr = std::make_unique<BStringView>("ArkInfoWindow:FileNameView", "");
    m_fileNameStr = fileNameStr.get();
    m_fileNameStr->SetFont(BFont::Bold());

    auto compressRatioBar = std::make_unique<BStatusBar>("ArkInfoWindow:CompressRatioBar",
                                                         str(S_COMPRESSION_RATIO), "");
    m_compressRatioBar = compressRatioBar.get();
    m_compressRatioBar->SetBarHeight(K_PROGRESSBAR_HEIGHT);
    m_compressRatioBar->SetBarColor(K_PROGRESS_COLOR);
    m_compressRatioBar->SetMaxValue(100);

    auto compressedSize = Label("ArkInfoWindow:CompressedSizeStr", "0 MiB (0 bytes)", false);
    m_compressedSizeStr = compressedSize.get();
    auto originalSize = Label("ArkInfoWindow:OriginalSizeStr", "0 MiB (0 bytes)", false);
    m_originalSizeStr = originalSize.get();
    auto fileCount = Label("ArkInfoWindow:FileCountStr", "0", false);
    m_fileCountStr = fileCount.get();
    auto folderCount = Label("ArkInfoWindow:FolderCountStr", "0", false);
    m_folderCountStr = folderCount.get();
    auto totalCount = Label("ArkInfoWindow:TotalCountStr", "0", false);
    m_totalCountStr = totalCount.get();

    // Other file infos like path, type, created, modified etc.
    auto type = Label("ArkInfoWindow:TypeStr", "-", false);
    m_typeStr = type.get();
    auto path = Label("ArkInfoWindow:PathStr", "/", false);
    m_pathStr = path.get();
    auto created = Label("ArkInfoWindow:CreatedStr", "-", false);
    m_createdStr = created.get();
    auto modified = Label("ArkInfoWindow:ModifiedStr", "-", false);
    m_modifiedStr = modified.get();

    BGridLayout* infoLayout = NULL;
    BGridLayout* detailLayout = NULL;
    BLayoutBuilder::Group<>(this, BOrientation::Vertical, 0)
        .AddGroup(BOrientation::Horizontal)
            .Add(std::move(infoBmpView), 0.0f)
            .Add(std::move(fileNameStr), 1.0f)
            .AddGlue()
            .SetInsets(K_MARGIN, K_MARGIN, K_MARGIN, K_MARGIN)
        .End()
        .Add(std::move(compressRatioBar))
        .AddGrid(kUseDefaultSpacing, 5)
            .GetLayout(&infoLayout)
            .Add(Label("ArkInfoWindow:_CompressedSizeStr", str(S_COMPRESSED_SIZE), true), 0, 0)
            .Add(std::move(compressedSize), 1, 0)
            .Add(Label("ArkInfoWindow:_OriginalSizeStr", str(S_ORIGINAL_SIZE), true), 0, 1)
            .Add(std::move(originalSize), 1, 1)
            .Add(Label("ArkInfoWindow:_FileCountStr", str(S_NUMBER_OF_FILES), true), 0, 2)
            .Add(std::move(fileCount), 1, 2)
            .Add(Label("ArkInfoWindow:_FolderCountStr", str(S_NUMBER_OF_FOLDERS), true), 0, 3)
            .Add(std::move(folderCount), 1, 3)
            .Add(Label("ArkInfoWindow:_TotalCountStr", str(S_TOTAL_ENTRIES), true), 0, 4)
            .Add(std::move(totalCount), 1, 4)
        .End()
        .AddStrut(10)
        .AddGrid(kUseDefaultSpacing, 5)
            .GetLayout(&detailLayout)
            .Add(Label("ArkInfoWindow:_TypeStr", str(S_TYPE), true), 0, 0)
            .Add(std::move(type), 1, 0)
            .Add(Label("ArkInfoWindow:_PathStr", str(S_PATH), true), 0, 1)
            .Add(std::move(path), 1, 1)
            .Add(Label("ArkInfoWindow:_CreatedStr", str(S_CREATED), true), 0, 2)
            .Add(std::move(created), 1, 2)
            .Add(Label("ArkInfoWindow:_ModifiedStr", str(S_MODIFIED), true), 0, 3)
            .Add(std::move(modified), 1, 3)
        .End()
        .SetInsets(4 * K_MARGIN, 2 * K_MARGIN, 4 * K_MARGIN, 2 * K_MARGIN);

    infoLayout->SetColumnWeight(0, 0);
    detailLayout->SetColumnWeight(0, 0);
    detailLayout->AlignLayoutWith(infoLayout, BOrientation::Horizontal);

    // Now that we have done w/ placing the cntrls, we will getinfo about the archive & write it to the cntrls
    FillDetails(archiver);

    // Center window on-screen
    CenterOnScreen();

    // Restore position from prefs (not size)
    if (_prefs_windows.FindBoolDef(kPfArkInfoWnd, true))
    {
        if (auto point = _prefs_windows.FindPoint(kPfArkInfoWndFrame))
            MoveTo(*point);
    }
}



bool ArkInfoWindow::QuitRequested()
{
    if (_prefs_windows.FindBoolDef(kPfArkInfoWnd, true))
        (void)_prefs_windows.SetPoint(kPfArkInfoWndFrame, {Frame().x0, Frame().y0});

    return BWindow::QuitRequested();
}



bool ArkInfoWindow::IsValid() const
{
    return m_valid;
}



void ArkInfoWindow::FillDetails(Archiver* archiver)
{
    // NewGUI port: the caller tells when the archive is missing (Haiku's version hid itself and
    // showed the alert)
    if (m_entry.Exists() == false)
        return;
    m_valid = true;

    BList* fileList = NULL;
    BList* dirList = NULL;
    archiver->GetLists(fileList, dirList);

    char nameBuf[B_FILE_NAME_LENGTH];
    m_entry.GetName(nameBuf);
    m_fileNameStr->SetText(nameBuf);

    BString buf;
    buf = ""; buf << dirList->CountItems();
    m_folderCountStr->SetText(buf.String());

    buf = ""; buf << fileList->CountItems();
    m_fileCountStr->SetText(buf.String());

    buf = ""; buf << fileList->CountItems() + dirList->CountItems();
    m_totalCountStr->SetText(buf.String());

    buf = ""; buf << archiver->ArchiveType() << " " << str(S_ARCHIVE);
    m_typeStr->SetText(buf.String());

    BEntry parent; BPath parentPath;
    m_entry.GetParent(&parent);
    parent.GetPath(&parentPath);
    m_pathStr->SetText(parentPath.Path());

    // NewGUI port: Linux file systems may not know when a file was created; then it is its last
    // status change, which is what Haiku's storage kit gives there
    time_t modTime = 0, crTime = 0;
    tm mod_tm, cr_tm;
    m_entry.GetModificationTime(&modTime);
    m_entry.GetCreationTime(&crTime);
    localtime_r(&modTime, &mod_tm);
    localtime_r(&crTime, &cr_tm);
    char dateTimeBuf[256];
    strftime(dateTimeBuf, 256, "%A, %B %d %Y, %I:%M:%S %p", &mod_tm);
    m_modifiedStr->SetText(dateTimeBuf);
    strftime(dateTimeBuf, 256, "%A, %B %d %Y, %I:%M:%S %p", &cr_tm);
    m_createdStr->SetText(dateTimeBuf);

    off_t compressedSize = 0;
    m_entry.GetSize(&compressedSize);
    buf = LocaleStringFromBytes(compressedSize);
    if (compressedSize >= 1024LL)
        buf << " (" << CommaFormatString(compressedSize) << " bytes)";
    m_compressedSizeStr->SetText(buf.String());

    // Compute the inflated size from archive entries
    int32 count = fileList->CountItems();
    off_t originalSize = 0L;
    for (int32 i = 0; i < count; i++)
    {
        ListEntry* item = ((HashEntry*)fileList->ItemAtFast(i))->m_clvItem;
        if (item)
            originalSize += item->m_length;
    }

    buf = LocaleStringFromBytes(originalSize);
    if (originalSize >= 1024LL)
        buf << " (" << CommaFormatString(originalSize) << " bytes)";
    m_originalSizeStr->SetText(buf.String());

    // Compute compression ratio (NewGUI port: none for an empty archive, Haiku's divided by 0)
    float ratio = originalSize > 0
                      ? static_cast<float>(100 * static_cast<double>(originalSize - compressedSize)
                                           / static_cast<double>(originalSize))
                      : -1;
    if (ratio < 0)        // For pure .tar files we cannot compute ratio at all, if so don't report -ve
        buf = "n/a";
    else
    {
        char ratioBuf[16];
        snprintf(ratioBuf, sizeof(ratioBuf), "%.1f", ratio);
        buf = "";
        buf << ratioBuf << "%";
    }
    m_compressRatioBar->Update(ratio > 0 ? ratio : 0, std::nullopt, std::string_view(buf.String()));
}

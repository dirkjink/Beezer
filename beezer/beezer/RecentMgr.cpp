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

#include <Entry.h>
#include <Path.h>

#include <libngui/Menu.hpp>
#include <libngui/MenuItem.hpp>
#include <libngui/Message.hpp>
#include <libngui/PopUpMenu.hpp>

#include <malloc.h>
#include <string.h>

#include <libbeezer/MsgConstants.hpp>
#include <beezer/Preferences.hpp>
#include <beezer/PrefsFields.hpp>
#include <beezer/RecentMgr.hpp>



int32 RecentMgr::m_maxInternalCount = 99;



RecentMgr::RecentMgr(int32 maxNumPaths, Preferences* pref, RecentItemType allowedPathType, bool showFullPath)
{
    m_maxNumPaths = maxNumPaths;
    m_prefs = pref;
    m_type = allowedPathType;
    m_showFullPath = showFullPath;
    m_command = M_RECENT_ITEM;

    LoadPrefs();
}



RecentMgr::~RecentMgr()
{
    SavePrefs();
    while (m_paths.CountItems() > 0)
        free(m_paths.RemoveItem((int32)0));
}



void RecentMgr::SetMaxPaths(int32 maxNumPaths)
{
    m_maxNumPaths = maxNumPaths;
}



void RecentMgr::SetShowFullPath(bool showFullPath)
{
    m_showFullPath = showFullPath;
}



void RecentMgr::SetCommand(uint32 command)
{
    m_command = command;
}



void RecentMgr::AddPath(const char* path)
{
    std::lock_guard<std::recursive_mutex> locker(m_lock);

    // NewGUI port: removes every copy (Haiku's version skipped the item after a removed one)
    for (int32 i = m_paths.CountItems() - 1; i >= 0; i--)
    {
        const char* existingPath = (const char*)m_paths.ItemAtFast(i);
        if (strcmp(existingPath, path) == 0)
            free(m_paths.RemoveItem(i));
    }

    // Clip away any paths that are more than m_maxInternalCount, we store
    // m_maxInternalCount paths maximum, and display "m_maxNumPaths" (see FillMenu())
    while (m_paths.CountItems() >= RecentMgr::m_maxInternalCount)
        free(m_paths.RemoveItem(m_paths.CountItems() - 1));

    m_paths.AddItem((void*)strdup(path), 0L);
}



void RecentMgr::RemovePath(const char* path)
{
    std::lock_guard<std::recursive_mutex> locker(m_lock);

    // NewGUI port: by the string (Haiku's version compared the pointer, which never matched)
    for (int32 i = m_paths.CountItems() - 1; i >= 0; i--)
    {
        if (strcmp((const char*)m_paths.ItemAtFast(i), path) == 0)
            free(m_paths.RemoveItem(i));
    }
}



std::unique_ptr<BMenu> RecentMgr::BuildMenu(const char* menuName, const char* fieldName,
                                            BMessenger targetForItems)
{
    auto recentMenu = std::make_unique<BMenu>(menuName != NULL ? menuName : "");
    FillMenu(recentMenu.get(), fieldName, targetForItems);
    return recentMenu;
}



std::unique_ptr<BPopUpMenu> RecentMgr::BuildPopUpMenu(const char* menuName, const char* fieldName,
                                                      BMessenger targetForItems)
{
    auto recentMenu = std::make_unique<BPopUpMenu>(menuName != NULL ? menuName : "", false, false);
    FillMenu(recentMenu.get(), fieldName, targetForItems);
    return recentMenu;
}



void RecentMgr::UpdateMenu(BMenu* recentMenu, const char* fieldName, BMessenger targetForItems)
{
    // Non-destructive way to update an existing menu (without deleting because for a BMenu that is part of
    // a BMenuField, you cannot delete and re-assign a new BMenu to a BMenuField because BMenuField does not
    // allow that, so this can be used to remove all items from a menu, and update with new items
    recentMenu->RemoveItems(0, recentMenu->CountItems());
    FillMenu(recentMenu, fieldName, targetForItems);
}



void RecentMgr::FillMenu(BMenu* menu, const char* fieldName, BMessenger target)
{
    std::lock_guard<std::recursive_mutex> locker(m_lock);

    // "menu" must be allocated before calling this function
    int32 addedCount = 0L;
    for (int32 i = 0; i < m_paths.CountItems(); i++)
    {
        if (addedCount >= m_maxNumPaths || addedCount >= RecentMgr::m_maxInternalCount)
            break;

        BPath path((const char*)m_paths.ItemAtFast(i));
        bool canAddInMenu = true;

        // For a file item, the file MUST exist AND must be a file
        // For a folder item, either it must exist AND be a folder or it must not exist
        BEntry dummyEntry(path.Path(), true);
        if (dummyEntry.Exists() == true)
        {
            if (m_type == ritFile && dummyEntry.IsFile() == false)
                canAddInMenu = false;
            else if (m_type == ritFolder && dummyEntry.IsDirectory() == false)
                canAddInMenu = false;
        }
        else if (m_type != ritFolder)    // MainWindow will create folder if needed
            canAddInMenu = false;

        if (canAddInMenu)
        {
            const char* displayPath = path.Path();
            if (m_showFullPath == false)
                displayPath = path.Leaf();

            auto targetMessage = std::make_unique<BMessage>(m_command);
            (void)targetMessage->AddString(fieldName, path.Path());
            menu->AddItem(std::make_unique<BMenuItem>(displayPath, std::move(targetMessage)));
            addedCount++;
        }
    }

    if (target.IsValid())
        menu->SetTargetForItems(target);
}



void RecentMgr::SavePrefs()
{
    // Save the recent path to preferences
    if (!m_prefs)
        return;

    std::lock_guard<std::recursive_mutex> locker(m_lock);
    m_prefs->MakeEmpty();
    for (int32 i = 0; i < m_paths.CountItems(); i++)
    {
        if (i >= RecentMgr::m_maxInternalCount)
            break;

        (void)m_prefs->AddString(kPfRecentPath, (const char*)m_paths.ItemAtFast(i));
    }

    m_prefs->WritePrefs();
}



void RecentMgr::LoadPrefs()
{
    if (!m_prefs)
        return;

    std::lock_guard<std::recursive_mutex> locker(m_lock);
    for (int32 i = 0; ; i++)
    {
        auto path = m_prefs->FindString(kPfRecentPath, i);
        if (!path)
            break;
        m_paths.AddItem((void*)strndup(path->data(), path->size()));
    }
}

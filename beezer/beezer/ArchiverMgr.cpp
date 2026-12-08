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

#include <stdlib.h>

#include <libngui/Alert.hpp>
#include <libngui/Menu.hpp>
#include <libngui/MenuItem.hpp>
#include <libngui/Message.hpp>
#include <libngui/PopUpMenu.hpp>

#include <libbeezer/Archiver.hpp>
#include <beezer/ArchiverMgr.hpp>
#include <beezer/LangStrings.hpp>
#include <libbeezer/MsgConstants.hpp>
#include <beezer/Preferences.hpp>
#include <beezer/PrefsFields.hpp>

#include <strings.h>



std::unique_ptr<BPopUpMenu> BuildArchiveTypesMenu(const BMessenger& target, BList* arkExtensions)
{
    // target is where the message will be sent when an archive type is selected from the menu
    auto arkTypePopUp = std::make_unique<BPopUpMenu>("");
    BList arkTypes = ArchiversInstalled(arkExtensions);
    for (int32 i = 0; i < arkTypes.CountItems(); i++)
    {
        auto clickMsg = std::make_unique<BMessage>(M_ARK_TYPE_SELECTED);
        (void)clickMsg->AddString(kText, (const char*)arkExtensions->ItemAtFast(i));
        auto arkTypeItem = std::make_unique<BMenuItem>((const char*)arkTypes.ItemAtFast(i), std::move(clickMsg));
        arkTypeItem->SetTarget(target);
        arkTypePopUp->AddItem(std::move(arkTypeItem));
        free(arkTypes.ItemAtFast(i));
    }

    return arkTypePopUp;
}



void ShowArchiverErrors(status_t result)
{
    // Tells the user of the archive program the archiver did not find (NewGUI's alerts do not wait)
    if (result == BZR_BINARY_MISSING)
    {
        (void)BAlert::Go(std::make_unique<BAlert>("error", str(S_BINARY_MISSING), str(S_OK), "", "",
                                                  BButtonWidth::AsUsual, BButtonSpacing::Even, BAlertType::Stop));
    }
    else if (result == BZR_OPTIONAL_BINARY_MISSING)
    {
        (void)BAlert::Go(std::make_unique<BAlert>("error", str(S_OPTIONAL_BINARY_MISSING), str(S_OK), "", "",
                                                  BButtonWidth::AsUsual, BButtonSpacing::Even, BAlertType::Info));
    }
}



void ToggleArchiverMenuItem(const Archiver* archiver, const BMessage* message)
{
    const BMenuItem* source = static_cast<const BMenuItem*>(message->GetPointer("source", NULL));
    if (archiver == NULL || archiver->SettingsMenu() == NULL || source == NULL)
        return;

    std::vector<BMenu*> menus = {archiver->SettingsMenu()};
    while (menus.empty() == false)
    {
        BMenu* menu = menus.back();
        menus.pop_back();
        for (int32 i = 0; i < menu->CountItems(); i++)
        {
            BMenuItem* item = menu->ItemAt(i);
            if (item->Submenu() != NULL)
                menus.push_back(item->Submenu());
            else if (item == source && menu->IsRadioMode() == false)
                item->SetMarked(!item->IsMarked());
        }
    }
}



Archiver* NewArchiver(const char* name, bool popupErrors, status_t* returnCode)
{
    Archiver* ark = ArchiverForType(name);
    if (!ark)
    {
        *returnCode = B_ERROR;
        return ark;
    }

    status_t result = ark->InitCheck();
    if (popupErrors)
        ShowArchiverErrors(result);

    *returnCode = result;
    return ark;
}



std::vector<std::pair<std::string, std::string>> ArchiveTypesAndExtensions()
{
    std::vector<std::pair<std::string, std::string>> types;
    BList extensions;
    BList names = ArchiversInstalled(&extensions);
    for (int32 i = 0; i < names.CountItems(); i++)
    {
        types.emplace_back((const char*)names.ItemAtFast(i), (const char*)extensions.ItemAtFast(i));
        free(names.ItemAtFast(i));
        free(extensions.ItemAtFast(i));
    }

    return types;
}



std::string ArchiveTypeForNewName(std::string& name)
{
    const std::vector<std::pair<std::string, std::string>> types = ArchiveTypesAndExtensions();
    if (types.empty())
        return std::string();

    // The longest extension the name ends with (".tar.gz" before ".gz")
    const std::pair<std::string, std::string>* found = NULL;
    for (const auto& type : types)
    {
        const std::string& extension = type.second;
        if (name.size() > extension.size()
            && strcasecmp(name.c_str() + name.size() - extension.size(), extension.c_str()) == 0
            && (found == NULL || extension.size() > found->second.size()))
        {
            found = &type;
        }
    }
    if (found != NULL)
        return found->first;

    // The default type, whose extension the name gets
    std::string defaultType(_prefs_misc.GetString(kPfDefaultArk, ""));
    const std::pair<std::string, std::string>* chosen = &types.back();
    for (const auto& type : types)
    {
        if (type.first == defaultType)
            chosen = &type;
    }
    name += chosen->second;
    return chosen->first;
}

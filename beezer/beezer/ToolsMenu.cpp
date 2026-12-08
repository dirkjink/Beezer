/*
 * Copyright 2026, Beezer contributors.
 * Distributed under the terms of the MIT License.
 */

#include <beezer/ToolsMenu.hpp>

#include <String.h>

#include <libngui/Application.hpp>
#include <libngui/Menu.hpp>
#include <libngui/MenuItem.hpp>
#include <libngui/Message.hpp>
#include <libngui/PopUpMenu.hpp>

#include <beezer/LangStrings.hpp>
#include <libbeezer/MsgConstants.hpp>


namespace {


void
AddToolItems(BMenu* menu)
{
    BString buf = str(S_FILE_SPLITTER_TITLE);
    buf << B_UTF8_ELLIPSIS;
    auto item = std::make_unique<BMenuItem>(buf.String(), std::make_unique<BMessage>(M_TOOLS_FILE_SPLITTER));
    item->SetTarget(AppMessenger());
    menu->AddItem(std::move(item));

    buf = str(S_FILE_JOINER_TITLE);
    buf << B_UTF8_ELLIPSIS;
    item = std::make_unique<BMenuItem>(buf.String(), std::make_unique<BMessage>(M_TOOLS_FILE_JOINER));
    item->SetTarget(AppMessenger());
    menu->AddItem(std::move(item));
}


} // namespace


std::unique_ptr<BMenu>
BuildToolsMenu()
{
    auto menu = std::make_unique<BMenu>(str(S_TOOLS));
    AddToolItems(menu.get());
    return menu;
}


std::unique_ptr<BPopUpMenu>
BuildToolsPopUpMenu()
{
    auto menu = std::make_unique<BPopUpMenu>("", false, false);
    AddToolItems(menu.get());
    return menu;
}

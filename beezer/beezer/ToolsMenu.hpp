/*
 * Copyright 2026, Beezer contributors.
 * Distributed under the terms of the MIT License.
 */
#ifndef _TOOLS_MENU_H
#define _TOOLS_MENU_H

#include <memory>

#include <libbeezer/NewGUI.hpp>

// NewGUI port: the tools menu (file splitter, file joiner) was a menu of the
// application that windows copied with Beezer::BuildToolsMenu() (by archiving
// it); windows build it themselves now (NewGUI has neither a be_app to ask nor
// menu archiving). Its items send to the application.
std::unique_ptr<BMenu> BuildToolsMenu();
std::unique_ptr<BPopUpMenu> BuildToolsPopUpMenu();

#endif /* _TOOLS_MENU_H */

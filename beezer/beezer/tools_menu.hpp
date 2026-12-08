/*
 * Copyright 2026, Beezer contributors.
 * Distributed under the terms of the MIT License.
 */
#pragma once

#include <libbeezer/newgui.hpp>

#include <memory>

// NewGUI port: the tools menu (file splitter, file joiner) was a menu of the
// application that windows copied with Beezer::BuildToolsMenu() (by archiving
// it); windows build it themselves now (NewGUI has neither a be_app to ask nor
// menu archiving). Its items send to the application.
std::unique_ptr<BMenu> build_tools_menu();
std::unique_ptr<BPopUpMenu> build_tools_pop_up_menu();

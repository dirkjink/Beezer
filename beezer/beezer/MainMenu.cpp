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

#include <String.h>

#include <libngui/Menu.hpp>
#include <libngui/MenuItem.hpp>
#include <libngui/Message.hpp>
#include <libngui/PopUpMenu.hpp>

#include <beezer/AppConstants.hpp>
#include <beezer/BitmapMenuItem.hpp>
#include <beezer/BitmapPool.hpp>
#include <beezer/LangStrings.hpp>
#include <beezer/MainMenu.hpp>
#include <libbeezer/MsgConstants.hpp>
#include <beezer/ToolsMenu.hpp>



namespace {


std::unique_ptr<BMenuItem> Item(const char* label, uint32 command, uint32 shortcut = 0,
                                BModifierFlags modifiers = {})
{
    return std::make_unique<BMenuItem>(label, std::make_unique<BMessage>(command), shortcut, modifiers);
}


} // namespace



MainMenu::MainMenu(gfx::Rect frame)
    : BMenuBar(frame, "MainMenu"),
      m_recentMenu(NULL),
      m_extractPathsMenu(NULL),
      m_extractSelPathsMenu(NULL),
      m_sortBySubMenu(NULL),
      m_sortOrderSubMenu(NULL)
{
    auto fileMenu = std::make_unique<BMenu>(str(S_FILE));
    m_fileMenu = fileMenu.get();
    m_fileMenu->AddItem(Item(str(S_NEW), M_FILE_NEW, 'N'));
    SetRecentMenu(std::make_unique<BMenu>(str(S_OPEN)));
    m_fileMenu->AddItem(Item(str(S_CLOSE), M_FILE_CLOSE, 'W'));
    m_fileMenu->AddSeparatorItem();
    m_fileMenu->AddItem(Item(str(S_DELETE), M_FILE_DELETE));
    m_fileMenu->AddItem(Item(str(S_ARCHIVE_INFO), M_FILE_ARCHIVE_INFO));
    m_fileMenu->AddSeparatorItem();
    m_fileMenu->AddItem(Item(str(S_PASSWORD), M_FILE_PASSWORD));

    auto editMenu = std::make_unique<BMenu>(str(S_EDIT));
    m_editMenu = editMenu.get();
    m_editMenu->AddItem(Item(str(S_COPY), M_EDIT_COPY, 'C'));
    m_editMenu->AddSeparatorItem();
    auto selectAllMenu = std::make_unique<BMenu>(str(S_SELECT_ALL));
    m_selectAllMenu = selectAllMenu.get();
    m_selectAllMenu->AddItem(Item(str(S_ALL_DIRS), M_EDIT_SELECT_ALL_DIRS));
    m_selectAllMenu->AddItem(Item(str(S_ALL_FILES), M_EDIT_SELECT_ALL_FILES));
    m_editMenu->AddItem(std::move(selectAllMenu));
    BMenuItem* selectAllItem = m_editMenu->FindItem(str(S_SELECT_ALL));
    selectAllItem->SetMessage(std::make_unique<BMessage>(M_EDIT_SELECT_ALL));
    selectAllItem->SetShortcut('A', {});
    m_editMenu->AddItem(Item(str(S_DESELECT_ALL), M_EDIT_DESELECT_ALL));
    m_editMenu->AddItem(Item(str(S_INVERT_SELECTION), M_EDIT_INVERT_SELECTION, 'I', BModifier::Shift));
    m_editMenu->AddSeparatorItem();
    m_editMenu->AddItem(Item(str(S_EXPAND_ALL), M_EDIT_EXPAND_ALL));
    m_editMenu->AddItem(Item(str(S_EXPAND_SELECTED), M_EDIT_EXPAND_SELECTED));
    m_editMenu->AddItem(Item(str(S_COLLAPSE_ALL), M_EDIT_COLLAPSE_ALL));
    m_editMenu->AddItem(Item(str(S_COLLAPSE_SELECTED), M_EDIT_COLLAPSE_SELECTED));
    m_editMenu->AddSeparatorItem();
    m_editMenu->AddItem(Item(str(S_PREFERENCES), M_EDIT_PREFERENCES));

    auto actionsMenu = std::make_unique<BMenu>(str(S_ACTIONS));
    m_actionsMenu = actionsMenu.get();
    m_actionsMenu->AddItem(Item(str(S_EXTRACT), M_ACTIONS_EXTRACT, 'X'));
    SetExtractPathsMenus(std::make_unique<BMenu>(str(S_EXTRACT_TO)),
                         std::make_unique<BMenu>(str(S_EXTRACT_SELECTED)));
    m_actionsMenu->AddItem(Item(str(S_VIEW), M_ACTIONS_VIEW, 'V'));
    m_actionsMenu->AddItem(Item(str(S_OPEN_WITH), M_ACTIONS_OPEN_WITH, 'O'));
    m_actionsMenu->AddSeparatorItem();
    m_actionsMenu->AddItem(Item(str(S_TEST), M_ACTIONS_TEST, 'T'));
    m_actionsMenu->AddItem(Item(str(S_SEARCH_ARCHIVE), M_ACTIONS_SEARCH_ARCHIVE, 'F'));
    m_actionsMenu->AddItem(Item(str(S_COMMENT), M_ACTIONS_COMMENT, 'C', BModifier::Shift));
    m_actionsMenu->AddSeparatorItem();
    m_actionsMenu->AddItem(Item(str(S_DELETE_IN_ACTIONS), M_ACTIONS_DELETE, 'D'));
    m_actionsMenu->AddItem(Item(str(S_CREATE_FOLDER), M_ACTIONS_CREATE_FOLDER, 'M'));
    m_actionsMenu->AddItem(Item(str(S_ADD), M_ACTIONS_ADD, 'A', BModifier::Shift));

    auto settingsMenu = std::make_unique<BMenu>(str(S_SETTINGS));
    m_settingsMenu = settingsMenu.get();
    m_settingsMenu->AddItem(Item(str(S_SAVE_AS_DEFAULT), M_SAVE_AS_DEFAULT));
    m_settingsMenu->AddItem(Item(str(S_SAVE_TO_ARCHIVE), M_SAVE_TO_ARCHIVE));
    m_settingsMenu->AddSeparatorItem();
    m_settingsMenu->AddItem(Item(str(S_TOOLBAR), M_TOGGLE_TOOLBAR));
    m_settingsMenu->FindItem(M_TOGGLE_TOOLBAR)->SetMarked(true);
    m_settingsMenu->AddItem(Item(str(S_INFOBAR), M_TOGGLE_INFOBAR));
    m_settingsMenu->FindItem(M_TOGGLE_INFOBAR)->SetMarked(true);
    m_settingsMenu->AddItem(Item(str(S_ACTIVITY_LOG), M_TOGGLE_LOG));
    m_settingsMenu->FindItem(M_TOGGLE_LOG)->SetMarked(true);

    auto columnsSubMenu = std::make_unique<BMenu>(str(S_COLUMNS));
    m_columnsSubMenu = columnsSubMenu.get();
    m_columnsSubMenu->AddItem(Item(str(S_COLUMN_NAME), M_TOGGLE_COLUMN_NAME));
    m_columnsSubMenu->ItemAt(0L)->SetEnabled(false);
    m_columnsSubMenu->AddItem(Item(str(S_COLUMN_SIZE), M_TOGGLE_COLUMN_SIZE));
    m_columnsSubMenu->AddItem(Item(str(S_COLUMN_PACKED), M_TOGGLE_COLUMN_PACKED));
    m_columnsSubMenu->AddItem(Item(str(S_COLUMN_RATIO), M_TOGGLE_COLUMN_RATIO));
    m_columnsSubMenu->AddItem(Item(str(S_COLUMN_PATH), M_TOGGLE_COLUMN_PATH));
    m_columnsSubMenu->AddItem(Item(str(S_COLUMN_DATE), M_TOGGLE_COLUMN_DATE));
    m_columnsSubMenu->AddItem(Item(str(S_COLUMN_METHOD), M_TOGGLE_COLUMN_METHOD));
    m_columnsSubMenu->AddItem(Item(str(S_COLUMN_CRC), M_TOGGLE_COLUMN_CRC));
    for (int32 i = 0; i < m_columnsSubMenu->CountItems(); i++)
        m_columnsSubMenu->ItemAt(i)->SetMarked(true);
    m_settingsMenu->AddItem(std::move(columnsSubMenu));

    auto foldingMenu = std::make_unique<BMenu>(str(S_SETTINGS_FOLDING));
    m_foldingMenu = foldingMenu.get();
    m_foldingMenu->SetRadioMode(true);
    m_foldingMenu->AddItem(std::make_unique<BMenuItem>(str(S_SETTINGS_FOLDING_NONE), nullptr));
    m_foldingMenu->AddItem(std::make_unique<BMenuItem>(str(S_SETTINGS_FOLDING_ONE), nullptr));
    m_foldingMenu->AddItem(std::make_unique<BMenuItem>(str(S_SETTINGS_FOLDING_TWO), nullptr));
    m_foldingMenu->AddItem(std::make_unique<BMenuItem>(str(S_SETTINGS_FOLDING_ALL), nullptr));
    m_foldingMenu->ItemAt(3)->SetMarked(true);
    m_settingsMenu->AddItem(std::move(foldingMenu));

    auto windowsMenu = std::make_unique<BMenu>(str(S_WINDOWS));
    m_windowsMenu = windowsMenu.get();

    auto systemMenu = std::make_unique<BMenu>("");
    BString strBuf = str(S_ABOUT);
    strBuf << " " << K_APP_TITLE << B_UTF8_ELLIPSIS;
    systemMenu->AddItem(Item(str(S_HELP), M_FILE_HELP));
    systemMenu->AddSeparatorItem();
    systemMenu->AddItem(Item(strBuf.String(), M_FILE_ABOUT));
    systemMenu->AddSeparatorItem();
    systemMenu->AddItem(Item(str(S_QUIT), M_FILE_QUIT, 'Q'));
    auto systemItem = std::make_unique<BitmapMenuItem>(std::move(systemMenu), _glob_bitmap_pool->m_smallAppIcon);
    m_systemMenu = systemItem.get();

    auto toolsMenu = BuildToolsMenu();
    m_toolsMenu = toolsMenu.get();

    AddItem(std::move(systemItem));
    AddItem(std::move(fileMenu));
    AddItem(std::move(editMenu));
    AddItem(std::move(actionsMenu));
    AddItem(std::move(toolsMenu));
    AddItem(std::move(settingsMenu));
    AddItem(std::move(windowsMenu));

    m_archiveContextMenu = std::make_unique<BPopUpMenu>("_cntxt", false, false);
    m_archiveContextMenu->AddItem(Item(str(S_CONTEXT_VIEW), M_ACTIONS_VIEW));
    m_archiveContextMenu->AddItem(Item(str(S_CONTEXT_OPEN_WITH), M_ACTIONS_OPEN_WITH));
    m_archiveContextMenu->AddItem(Item(str(S_CONTEXT_EXTRACT), M_ACTIONS_EXTRACT_SELECTED));
    m_archiveContextMenu->AddItem(Item(str(S_CONTEXT_DELETE), M_ACTIONS_DELETE));
    m_archiveContextMenu->AddSeparatorItem();
    m_archiveContextMenu->AddItem(Item(str(S_CONTEXT_COPY), M_CONTEXT_COPY));
    m_archiveContextMenu->AddSeparatorItem();
    m_archiveContextMenu->AddItem(Item(str(S_CONTEXT_SELECT), M_CONTEXT_SELECT));
    m_archiveContextMenu->AddItem(Item(str(S_CONTEXT_DESELECT), M_CONTEXT_DESELECT));

    m_logContextMenu = std::make_unique<BPopUpMenu>("_cntxt", false, false);
    m_logContextMenu->AddItem(Item(str(S_LOG_CONTEXT_CLEAR), M_LOG_CONTEXT_CLEAR));
    m_logContextMenu->AddItem(Item(str(S_LOG_CONTEXT_COPY), M_LOG_CONTEXT_COPY));
}



MainMenu::~MainMenu()
{
}



void MainMenu::SetRecentMenu(std::unique_ptr<BMenu> menu)
{
    if (m_recentMenu != NULL)
        (void)m_fileMenu->RemoveItem(m_recentMenu);

    m_recentMenu = menu.get();
    m_fileMenu->AddItem(std::move(menu), 1);
    BMenuItem* openItem = m_recentMenu->Superitem();
    openItem->SetLabel(str(S_OPEN));
    openItem->SetMessage(std::make_unique<BMessage>(M_FILE_OPEN));
    openItem->SetShortcut('O', {});
}



BMenu* MainMenu::RecentMenu() const
{
    return m_recentMenu;
}



void MainMenu::SetExtractPathsMenus(std::unique_ptr<BMenu> extractTo, std::unique_ptr<BMenu> extractSelected)
{
    // Preserve enabled/disabled state
    bool extractSelEnabled = true;
    if (m_extractPathsMenu != NULL)
        (void)m_actionsMenu->RemoveItem(m_extractPathsMenu);
    if (m_extractSelPathsMenu != NULL)
    {
        extractSelEnabled = m_extractSelPathsMenu->Superitem()->IsEnabled();
        (void)m_actionsMenu->RemoveItem(m_extractSelPathsMenu);
    }

    m_extractPathsMenu = extractTo.get();
    m_actionsMenu->AddItem(std::move(extractTo), 1);
    BMenuItem* extractItem = m_extractPathsMenu->Superitem();
    extractItem->SetLabel(str(S_EXTRACT_TO));
    extractItem->SetMessage(std::make_unique<BMessage>(M_ACTIONS_EXTRACT_TO));
    extractItem->SetShortcut('X', BModifier::Shift);

    m_extractSelPathsMenu = extractSelected.get();
    m_actionsMenu->AddItem(std::move(extractSelected), 2);
    BMenuItem* extractSelItem = m_extractSelPathsMenu->Superitem();
    extractSelItem->SetLabel(str(S_EXTRACT_SELECTED));
    extractSelItem->SetMessage(std::make_unique<BMessage>(M_ACTIONS_EXTRACT_SELECTED));
    extractSelItem->SetShortcut('S', BModifier::Shift);
    extractSelItem->SetEnabled(extractSelEnabled);
}



BMenu* MainMenu::ExtractPathsMenu() const
{
    return m_extractPathsMenu;
}

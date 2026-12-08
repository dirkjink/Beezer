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

#ifndef _BEEZER_LIST_VIEW_H
#define _BEEZER_LIST_VIEW_H

#include <libngui/ColumnListView.hpp>

#include <functional>
#include <string>
#include <vector>

#include <libbeezer/NewGUI.hpp>

class ListEntry;

// NewGUI port: the list of an archive's entries is NewGUI's BColumnListView (Haiku's version was
// built on the ColumnListView of Be's days). Its rows are ListEntry objects, a folder's entries are
// its subrows. The list keeps Beezer's way of working: the window hears of selection changes
// (M_SELECTION_CHANGED with the count and the bytes), Enter and double clicks (M_ENTER), Delete
// (M_ACTIONS_DELETE) and gets the context menu with a secondary click; folders can have their entries
// selected along. What BColumnListView does itself (moving with the keys, expanding with left and
// right) it does as NewGUI does it. Dragging rows asks the window (SetDragHandler()), which
// extracts them and drags the files; files dropped on the rows go to the window as M_ADD with
// the folder they are dropped in (kDropFolder).
class BeezerListView : public BColumnListView
{
    public:
        BeezerListView(const char* name);
        virtual ~BeezerListView();

        // Inherited hooks
        void                KeyDown(std::string_view bytes) override;
        void                SelectionChanged() override;
        void                ItemInvoked() override;
        bool                InitiateDrag(gfx::Point where, bool wasSelected) override;
        void                MessageDropped(BMessage* message, gfx::Point where) override;

        // Additional hooks
        void                AddColumns();
        BColumn*            ColumnFor(int32 field) const;
        void                SendSelectionMessage(bool send);
        void                PostSelectionMessage(int32 count, int64 bytes);
        void                SetContextMenu(BPopUpMenu* menu);
        void                SetDragHandler(std::function<bool(gfx::Point)> handler);
        void                ShowContextMenu();

        std::vector<ListEntry*> Selection() const;
        ListEntry*          FirstSelected() const;
        ListEntry*          Superitem(const ListEntry* item) const;
        std::vector<ListEntry*> SubItems(ListEntry* superItem, bool recursive) const;
        std::vector<ListEntry*> AllEntries() const;
        std::vector<ListEntry*> VisibleEntries() const;
        void                SelectSubItems(ListEntry* superItem);
        void                DeselectSubItems(ListEntry* superItem);
        void                SelectSubItemsOfSelection(bool select);
        void                InvertSelection();
        void                SelectAll();
        void                SelectAllEx(bool superItems);
        void                DeselectAll();
        void                ToggleAllSuperItems(bool expand);
        void                ToggleSelectedSuperItems(bool expand);
        int32               SelectionCount() const;
        bool                HasSelection() const;
        void                CopyToClipboard(char columnSeparator);
        std::string         FieldText(ListEntry* entry, int32 field) const;
        int32               Search(const BMessage* message, std::string& errorString);
        void                GetState(BMessage& msg) const;
        void                SetState(const BMessage* msg);

    private:
        void                VisibleRows(BRow* parent, std::vector<BRow*>& rows) const;
        void                AllRows(BRow* parent, std::vector<BRow*>& rows) const;

        // Private members
        BPopUpMenu*         m_contextMenu;
        bool                m_sendSelectionMessage;
        BColumn*            m_columns[8];
        std::function<bool(gfx::Point)> m_dragHandler;
};

#endif /* _BEEZER_LIST_VIEW_H */

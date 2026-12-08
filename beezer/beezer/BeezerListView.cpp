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

#include <libngui/AppDefs.hpp>
#include <libngui/Bitmap.hpp>
#include <libngui/Clipboard.hpp>
#include <libngui/ColumnTypes.hpp>
#include <libngui/InterfaceDefs.hpp>
#include <libngui/MenuItem.hpp>
#include <libngui/Message.hpp>
#include <libngui/MessageFilter.hpp>
#include <libngui/PopUpMenu.hpp>
#include <libngui/Window.hpp>

#include <cmath>
#include <cstdlib>
#include <span>
#include <strings.h>

#include <beezer/BeezerListView.hpp>
#include <beezer/LangStrings.hpp>
#include <libbeezer/ListEntry.hpp>
#include <libbeezer/MsgConstants.hpp>
#include <beezer/RegExString/RegExString.hpp>



namespace {


// The name with the entry's icon before it; folders come before files when sorted by name, as in
// Haiku's version
class NameColumn : public BStringColumn
{
    public:
        using BStringColumn::BStringColumn;

        void DrawField(BField* field, BView* owner, DrawContext& context, gfx::Rect rect,
                       const gfx::Color& textColor) override
        {
            constexpr float side = 16;
            if (auto* named = dynamic_cast<ListEntryNameField*>(field); named != NULL && named->Icon() != NULL)
            {
                const gfx::Rect pixels = named->Icon()->Bounds();
                const float x = rect.x0 + 2;
                const float y = std::round(rect.y0 + (rect.Height() - side) / 2);
                context.canvas.DrawImage(named->Icon()->Image(), {0, 0, pixels.Width(), pixels.Height()},
                                         {x, y, x + side, y + side});
            }
            rect.x0 += side + 2;
            BStringColumn::DrawField(field, owner, context, rect, textColor);
        }

        int CompareFields(BField* field1, BField* field2) override
        {
            auto* name1 = dynamic_cast<ListEntryNameField*>(field1);
            auto* name2 = dynamic_cast<ListEntryNameField*>(field2);
            if (name1 != NULL && name2 != NULL && name1->IsFolder() != name2->IsFolder())
                return name1->IsFolder() ? -1 : 1;
            if (name1 != NULL && name2 != NULL)
                return strcasecmp(name1->String().c_str(), name2->String().c_str());
            return BStringColumn::CompareFields(field1, field2);
        }
};


// The compression ratio ("12.5%"), compared as a number
class RatioColumn : public BStringColumn
{
    public:
        using BStringColumn::BStringColumn;

        int CompareFields(BField* field1, BField* field2) override
        {
            const double ratio1 = atof(static_cast<BStringField*>(field1)->String().c_str());
            const double ratio2 = atof(static_cast<BStringField*>(field2)->String().c_str());
            return ratio1 < ratio2 ? -1 : ratio1 > ratio2 ? 1 : 0;
        }
};


ListEntry* AsEntry(BRow* row)
{
    return static_cast<ListEntry*>(row);
}


} // namespace



BeezerListView::BeezerListView(const char* name)
    : BColumnListView(name, BViewFlag::WillDraw | BViewFlag::FrameEvents | BViewFlag::Navigable,
                      BBorderStyle::None, true),
      m_contextMenu(NULL),
      m_sendSelectionMessage(true),
      m_columns{}
{
    SetSelectionMode(BListViewType::MultipleSelection);

    // NewGUI port: a secondary click on the rows opens the context menu (Haiku's version handled
    // MouseDown() of the list itself, which NewGUI's BColumnListView leaves to its own row view)
    ScrollView()->AddFilter(std::make_unique<BMessageFilter>(kMouseDown,
        [this](BMessage* message, BHandler**, BMessageFilter*)
        {
            if ((message->GetInt32("buttons", 1) & 2) == 0 || m_contextMenu == NULL)
                return BFilterResult::Dispatch;

            gfx::Point where;
            uint32 buttons;
            ScrollView()->GetMouse(&where, &buttons);
            BRow* row = RowAt(where);
            if (row == NULL)
                return BFilterResult::Skip;

            if (row->IsSelected() == false)
            {
                BColumnListView::DeselectAll();
                AddToSelection(row);
            }
            ShowContextMenu();
            return BFilterResult::Skip;
        }));
}



BeezerListView::~BeezerListView()
{
}



void BeezerListView::AddColumns()
{
    // The widths of Haiku's version; ratio, method and CRC a little wider for NewGUI's font, which
    // is wider than Haiku's 10 point font
    const float maxWidth = 10000;
    auto add = [this](std::unique_ptr<BColumn> column, int32 field)
    {
        m_columns[field] = column.get();
        AddColumn(std::move(column), field);
    };
    add(std::make_unique<NameColumn>(str(S_COLUMN_NAME), 166, 40, maxWidth, TruncationMode::End), kNameField);
    add(std::make_unique<BSizeColumn>(str(S_COLUMN_SIZE), 69, 20, maxWidth, BHorizontalAlignment::Right),
        kSizeField);
    add(std::make_unique<BSizeColumn>(str(S_COLUMN_PACKED), 69, 20, maxWidth, BHorizontalAlignment::Right),
        kPackedField);
    add(std::make_unique<RatioColumn>(str(S_COLUMN_RATIO), 55, 20, maxWidth, TruncationMode::End,
                                      BHorizontalAlignment::Right), kRatioField);
    add(std::make_unique<BStringColumn>(str(S_COLUMN_PATH), 120, 20, maxWidth), kPathField);
    add(std::make_unique<BDateColumn>(str(S_COLUMN_DATE), 130, 20, maxWidth), kDateField);
    add(std::make_unique<BStringColumn>(str(S_COLUMN_METHOD), 70, 20, maxWidth), kMethodField);
    add(std::make_unique<BStringColumn>(str(S_COLUMN_CRC), 75, 20, maxWidth), kCrcField);

    SetSortColumn(m_columns[kNameField], false, true);
}



BColumn* BeezerListView::ColumnFor(int32 field) const
{
    return field >= 0 && field < 8 ? m_columns[field] : NULL;
}



void BeezerListView::KeyDown(std::string_view bytes)
{
    if (bytes.size() == 1 && bytes[0] == keys::kDelete)
    {
        if (HasSelection() && Window() != NULL)
            (void)Window()->PostMessage(M_ACTIONS_DELETE);
        return;
    }

    BColumnListView::KeyDown(bytes);
}



void BeezerListView::ItemInvoked()
{
    // Enter or a double click: a file is viewed; a folder is expanded, or has its entries selected
    // if it is (Haiku's version)
    ListEntry* item = AsEntry(FocusRow());
    if (item == NULL || Window() == NULL)
        return;

    BMessage msg(M_ENTER);
    if (item->IsSuperItem())
    {
        if (item->IsExpanded() == false)
        {
            ExpandOrCollapse(item, true);
            return;
        }
        (void)msg.AddBool(kSuperItem, true);
        SelectSubItems(item);
    }
    (void)Window()->PostMessage(msg);
}



bool BeezerListView::InitiateDrag(gfx::Point where, bool /*wasSelected*/)
{
    // The window extracts the selection and starts the drag (Haiku's version dragged a message
    // that Tracker answered with the folder to extract to)
    return m_dragHandler ? m_dragHandler(where) : false;
}



void BeezerListView::SetDragHandler(std::function<bool(gfx::Point)> handler)
{
    m_dragHandler = std::move(handler);
}



void BeezerListView::MessageDropped(BMessage* message, gfx::Point where)
{
    // Files dropped on the rows are added: in the folder dropped on, in the folder of the file
    // dropped on, at the top below the rows (Haiku's version drew a line to show where)
    if (message->HasString("paths") == false || Window() == NULL)
        return;

    BString folder;
    if (ListEntry* entry = AsEntry(RowAt(where)))
        folder = entry->IsSuperItem() ? entry->m_fullPath : entry->m_dirPath;

    BMessage add(*message);
    add.what = M_ADD;
    (void)add.SetString(kDropFolder, folder.String());
    (void)Window()->PostMessage(add);
}



void BeezerListView::PostSelectionMessage(int32 count, int64 bytes)
{
    if (Window() == NULL)
        return;

    BMessage msg(M_SELECTION_CHANGED);
    (void)msg.AddInt32(kCount, count);
    (void)msg.AddInt64(kBytes, bytes);
    (void)Window()->PostMessage(msg);
}



void BeezerListView::SelectionChanged()
{
    // Notify our parent window about changes with the selection
    if (m_sendSelectionMessage)
    {
        int32 count = 0;
        int64 bytes = 0;
        for (ListEntry* entry : Selection())
        {
            count++;
            bytes += entry->m_length;
        }
        PostSelectionMessage(count, bytes);
    }

    BColumnListView::SelectionChanged();
}



void BeezerListView::SendSelectionMessage(bool send)
{
    m_sendSelectionMessage = send;
}



void BeezerListView::SetContextMenu(BPopUpMenu* menu)
{
    m_contextMenu = menu;
}



void BeezerListView::ShowContextMenu()
{
    if (m_contextMenu == NULL || Window() == NULL)
        return;

    // "View" and "Open with" only when a file is selected, even one
    bool enabler = false;
    for (ListEntry* item : Selection())
    {
        if (item->IsSuperItem() == false)
        {
            enabler = true;
            break;
        }
    }
    if (BMenuItem* viewItem = m_contextMenu->FindItem(M_ACTIONS_VIEW))
        viewItem->SetEnabled(enabler);
    if (BMenuItem* openWithItem = m_contextMenu->FindItem(M_ACTIONS_OPEN_WITH))
        openWithItem->SetEnabled(enabler);

    gfx::Point where;
    uint32 buttons;
    ScrollView()->GetMouse(&where, &buttons);
    BMessenger window(Window());
    BPopUpMenu::GoOptions options;
    (void)m_contextMenu->Go(ScrollView()->ConvertToScreen(where), options, [window](BMenuItem* selectedItem)
    {
        if (selectedItem != NULL && selectedItem->Message() != NULL)
            (void)window.SendMessage(*selectedItem->Message());
    });
}



void BeezerListView::VisibleRows(BRow* parent, std::vector<BRow*>& rows) const
{
    for (int32 i = 0; i < CountRows(parent); i++)
    {
        BRow* row = RowAt(i, parent);
        rows.push_back(row);
        if (row->IsExpanded())
            VisibleRows(row, rows);
    }
}



void BeezerListView::AllRows(BRow* parent, std::vector<BRow*>& rows) const
{
    for (int32 i = 0; i < CountRows(parent); i++)
    {
        BRow* row = RowAt(i, parent);
        rows.push_back(row);
        AllRows(row, rows);
    }
}



std::vector<ListEntry*> BeezerListView::Selection() const
{
    // Selected rows are visible ones (collapsing a folder deselects its entries); walking them once
    // is linear, CurrentSelection(row) looks for the row each time
    std::vector<BRow*> rows;
    VisibleRows(NULL, rows);
    std::vector<ListEntry*> selection;
    for (BRow* row : rows)
    {
        if (row->IsSelected())
            selection.push_back(AsEntry(row));
    }
    return selection;
}



ListEntry* BeezerListView::FirstSelected() const
{
    return AsEntry(CurrentSelection());
}



ListEntry* BeezerListView::Superitem(const ListEntry* item) const
{
    BRow* parent = NULL;
    bool visible = false;
    if (item == NULL || FindParent(item, &parent, &visible) == false)
        return NULL;
    return AsEntry(parent);
}



std::vector<ListEntry*> BeezerListView::SubItems(ListEntry* superItem, bool recursive) const
{
    std::vector<BRow*> rows;
    if (recursive)
        AllRows(superItem, rows);
    else
    {
        for (int32 i = 0; i < CountRows(superItem); i++)
            rows.push_back(RowAt(i, superItem));
    }

    std::vector<ListEntry*> entries;
    entries.reserve(rows.size());
    for (BRow* row : rows)
        entries.push_back(AsEntry(row));
    return entries;
}



std::vector<ListEntry*> BeezerListView::AllEntries() const
{
    std::vector<BRow*> rows;
    AllRows(NULL, rows);
    std::vector<ListEntry*> entries;
    entries.reserve(rows.size());
    for (BRow* row : rows)
        entries.push_back(AsEntry(row));
    return entries;
}



std::vector<ListEntry*> BeezerListView::VisibleEntries() const
{
    std::vector<BRow*> rows;
    VisibleRows(NULL, rows);
    std::vector<ListEntry*> entries;
    entries.reserve(rows.size());
    for (BRow* row : rows)
        entries.push_back(AsEntry(row));
    return entries;
}



void BeezerListView::SelectSubItems(ListEntry* superItem)
{
    // The visible entries below the folder (NewGUI selects visible rows only); one message at the end
    bool t = m_sendSelectionMessage;
    m_sendSelectionMessage = false;
    std::vector<BRow*> rows;
    if (superItem->IsExpanded())
        VisibleRows(superItem, rows);
    bool selected = false;
    for (BRow* row : rows)
    {
        if (row->IsSelected() == false)
        {
            AddToSelection(row);
            selected = true;
        }
    }
    m_sendSelectionMessage = t;
    if (selected)
        SelectionChanged();
}



void BeezerListView::DeselectSubItems(ListEntry* superItem)
{
    bool t = m_sendSelectionMessage;
    m_sendSelectionMessage = false;
    std::vector<BRow*> rows;
    VisibleRows(superItem, rows);
    for (BRow* row : rows)
        Deselect(row);
    m_sendSelectionMessage = t;
    SelectionChanged();
}



void BeezerListView::SelectSubItemsOfSelection(bool select)
{
    for (ListEntry* item : Selection())
    {
        if (item->IsSuperItem() == false)
            continue;
        if (select)
            SelectSubItems(item);
        else
            DeselectSubItems(item);
    }
}



void BeezerListView::InvertSelection()
{
    bool t = m_sendSelectionMessage;
    m_sendSelectionMessage = false;
    std::vector<BRow*> rows;
    VisibleRows(NULL, rows);
    int32 count = 0;
    int64 bytes = 0;
    for (BRow* row : rows)
    {
        if (row->IsSelected())
            Deselect(row);
        else
        {
            AddToSelection(row);
            count++;
            bytes += AsEntry(row)->m_length;
        }
    }
    m_sendSelectionMessage = t;
    if (m_sendSelectionMessage)
        PostSelectionMessage(count, bytes);
}



void BeezerListView::SelectAll()
{
    bool t = m_sendSelectionMessage;
    m_sendSelectionMessage = false;
    std::vector<BRow*> rows;
    VisibleRows(NULL, rows);
    int64 bytes = 0;
    for (BRow* row : rows)
    {
        bytes += AsEntry(row)->m_length;
        AddToSelection(row);
    }
    m_sendSelectionMessage = t;
    if (m_sendSelectionMessage)
        PostSelectionMessage((int32)rows.size(), bytes);
}



void BeezerListView::SelectAllEx(bool superItems)
{
    // Only folders (superItems) or only files
    bool t = m_sendSelectionMessage;
    m_sendSelectionMessage = false;
    BColumnListView::DeselectAll();
    std::vector<BRow*> rows;
    VisibleRows(NULL, rows);
    for (BRow* row : rows)
    {
        if (AsEntry(row)->IsSuperItem() == superItems)
            AddToSelection(row);
    }
    m_sendSelectionMessage = t;
    SelectionChanged();
}



void BeezerListView::DeselectAll()
{
    bool t = m_sendSelectionMessage;
    m_sendSelectionMessage = false;
    BColumnListView::DeselectAll();
    m_sendSelectionMessage = t;
    SelectionChanged();
}



void BeezerListView::ToggleAllSuperItems(bool expand)
{
    bool t = m_sendSelectionMessage;
    m_sendSelectionMessage = false;
    std::vector<BRow*> rows;
    AllRows(NULL, rows);
    // Inner folders first when collapsing, so that each is collapsed while visible
    if (!expand)
        std::reverse(rows.begin(), rows.end());
    for (BRow* row : rows)
    {
        if (AsEntry(row)->IsSuperItem())
            ExpandOrCollapse(row, expand);
    }
    m_sendSelectionMessage = t;
    SelectionChanged();
}



void BeezerListView::ToggleSelectedSuperItems(bool expand)
{
    bool t = m_sendSelectionMessage;
    m_sendSelectionMessage = false;
    for (ListEntry* item : Selection())
    {
        if (item->IsSuperItem())
            ExpandOrCollapse(item, expand);
    }
    m_sendSelectionMessage = t;
    SelectionChanged();
}



int32 BeezerListView::SelectionCount() const
{
    return (int32)Selection().size();
}



bool BeezerListView::HasSelection() const
{
    return CurrentSelection() != NULL;
}



void BeezerListView::CopyToClipboard(char columnSeparator)
{
    // The fields of the visible columns of the selected rows, a line each
    BString buf;
    for (ListEntry* item : Selection())
    {
        for (int32 i = 0; i < CountColumns(); i++)
        {
            BColumn* column = ColumnAt(i);
            if (column == NULL || column->IsVisible() == false)
                continue;
            buf << FieldText(item, column->LogicalFieldNum()).c_str();
            buf << columnSeparator;
        }
        buf << '\n';
    }

    if (buf.Length() == 0)
        return;

    BClipboard& clipboard = BClipboard::System();
    if (clipboard.Lock())
    {
        (void)clipboard.Clear();
        if (BMessage* clip = clipboard.Data())
        {
            (void)clip->AddData("text/plain", BTypeCode::Mime,
                                std::as_bytes(std::span(buf.String(), (size_t)buf.Length())));
            (void)clipboard.Commit();
        }
        clipboard.Unlock();
    }
}



std::string BeezerListView::FieldText(ListEntry* entry, int32 fieldIndex) const
{
    // The text of a field as its column shows it
    BColumn* column = ColumnFor(fieldIndex);
    BField* field = entry->GetField(fieldIndex);
    std::string text;
    if (column == NULL || field == NULL)
        return text;

    if (auto* string = dynamic_cast<BStringColumn*>(column))
        string->GetFieldText(field, &text);
    else if (auto* size = dynamic_cast<BSizeColumn*>(column))
        size->GetFieldText(field, &text);
    else if (auto* date = dynamic_cast<BDateColumn*>(column))
        date->GetFieldText(field, &text);
    return text;
}



int32 BeezerListView::Search(const BMessage* message, std::string& errorString)
{
    // Selects the entries whose field matches the expression of the search window's message: in
    // all entries (folders expanded), the visible ones or the selection; returns how many matched,
    // -1 with errorString for a wrong regular expression
    bool t = m_sendSelectionMessage;
    m_sendSelectionMessage = false;

    RegExStringExpressionType expressionType = (RegExStringExpressionType)message->GetInt32(kExprType, kContains);
    std::string expression(message->GetString(kExpr, ""));
    int32 field = message->GetInt32(kSearchField, kNameField);
    bool invertSelection = message->GetBool(kInvertSelection, false);
    bool ignoreCase = message->GetBool(kIgnoreCase, true);
    bool addToSelection = message->GetBool(kAddToSelection, false);
    bool searchSelection = message->GetBool(kSearchSelection, false);
    bool allFiles = message->GetBool(kAllFiles, false);
    errorString.clear();

    if (expressionType == kRegexpMatch)
    {
        RegExp regExpr(expression.c_str());
        if (regExpr.InitCheck() != B_OK)
        {
            errorString = regExpr.ErrorString() != NULL ? regExpr.ErrorString() : "";
            m_sendSelectionMessage = t;
            SelectionChanged();
            return -1;
        }
    }

    if (addToSelection == false && searchSelection == false)
        BColumnListView::DeselectAll();

    // All entries: the folders are expanded first (NewGUI keeps the selection when expanding)
    if (allFiles && searchSelection == false)
        ToggleAllSuperItems(true);

    auto matches = [&](ListEntry* entry)
    {
        RegExString text(FieldText(entry, field).c_str());
        return text.Matches(expression.c_str(), !ignoreCase, expressionType) ^ invertSelection;
    };

    int32 found = 0L;
    if (searchSelection == false)
    {
        for (ListEntry* entry : VisibleEntries())
        {
            if (matches(entry))
            {
                found++;
                AddToSelection(entry);
            }
        }
    }
    else
    {
        // Search through selection; addToSelection works as "Deselect unmatched entries" here
        for (ListEntry* entry : Selection())
        {
            if (matches(entry))
                found++;
            else if (addToSelection)
                Deselect(entry);
        }
    }

    if (BRow* first = CurrentSelection())
        ScrollTo(first);

    // Restore selection message bool
    m_sendSelectionMessage = t;
    SelectionChanged();
    return found;
}



void BeezerListView::GetState(BMessage& msg) const
{
    // NewGUI port: NewGUI's BColumnListView keeps widths, visibility, order and sorting itself
    SaveState(&msg);
}



void BeezerListView::SetState(const BMessage* msg)
{
    if (msg != NULL && msg->IsEmpty() == false)
        LoadState(*msg);
}

/*
 * Copyright 2026, Beezer contributors.
 * Distributed under the terms of the MIT License.
 */
#ifndef _BEEZER_NEWGUI_H
#define _BEEZER_NEWGUI_H

// NewGUI port: Beezer's code names NewGUI's classes without the namespace,
// as it named Haiku's. Headers include this one instead of declaring
// "class BMessage;" in the global namespace: a global declaration would be a
// second BMessage next to ngui::BMessage, and every use ambiguous. Haiku's
// Storage and Support Kits (HaikuKits) stay in the global namespace; they
// have none of these classes.

namespace ngui {

class BAlert;
class BBitmap;
class BBox;
class BButton;
class BCheckBox;
class BColorControl;
class BColumn;
class BColumnListView;
class BFilePanel;
class BHandler;
class BInvoker;
class BListView;
class BLooper;
class BMenu;
class BMenuBar;
class BMenuField;
class BMenuItem;
class BMessage;
class BMessageRunner;
class BMessenger;
class BPopUpMenu;
class BRadioButton;
class BRow;
class BScrollView;
class BSplitView;
class BStatusBar;
class BStringView;
class BTextControl;
class BTextView;
class BView;
class BWindow;

}  // namespace ngui

using namespace ngui;

#endif /* _BEEZER_NEWGUI_H */

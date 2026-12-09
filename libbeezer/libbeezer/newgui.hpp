/*
 * Copyright 2026, Beezer contributors.
 * Distributed under the terms of the MIT License.
 */
#pragma once

// NewGUI port: Beezer's code names NewGUI's classes without the namespace,
// as it named Haiku's: the namespace beezer takes in ngui below, and the
// program's namespace beezer_app takes in beezer (beezer/namespaces.hpp).
// Headers include this one instead of declaring "class BMessage;" themselves:
// a declaration in Beezer's namespace would be a second BMessage next to
// ngui::BMessage, and every use ambiguous. Haiku's Storage and Support Kits
// (HaikuKits) stay in the global namespace; they have none of these classes.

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

namespace beezer {

// The using directive in a header (CONVENTION.md, section "Beezer"): only
// code in Beezer's namespaces sees it, not the global namespace.
using namespace ngui;

}  // namespace beezer

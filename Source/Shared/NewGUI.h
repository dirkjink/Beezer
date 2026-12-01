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

class BBitmap;
class BHandler;
class BLooper;
class BMenu;
class BMenuItem;
class BMessage;
class BMessenger;
class BPopUpMenu;
class BRow;
class BView;
class BWindow;

} // namespace ngui

using namespace ngui;

#endif /* _BEEZER_NEWGUI_H */

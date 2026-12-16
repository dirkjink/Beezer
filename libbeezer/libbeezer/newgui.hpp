/*
 * Copyright 2026, Beezer contributors.
 * Distributed under the terms of the MIT License.
 */
#pragma once

// NewGUI port: Beezer's code names NewGUI's classes without the namespace,
// as it named Haiku's: the namespace beezer takes in ngui below, and the
// program's namespace beezer_app takes in beezer (beezer/namespaces.hpp).
// Headers include this one instead of declaring "class Message;" themselves:
// a declaration in Beezer's namespace would be a second Message next to
// ngui::Message, and every use ambiguous. Haiku's Storage and Support Kits
// (HaikuKits) stay in the global namespace; they have none of these classes.

namespace ngui {

class Handler;
class Invoker;
class Looper;
// GoogleTest's testing::Message is another class of that name
class Message;  // NOLINT(bugprone-forward-declaration-namespace)
class MessageRunner;
class Messenger;
class View;
class Window;

}  // namespace ngui

namespace ngui::gfx {

class Bitmap;

}  // namespace ngui::gfx

namespace ngui::layout {

class SplitView;

}  // namespace ngui::layout

namespace ngui::widgets {

class Alert;
class Button;
class CheckBox;
class ColorControl;
class Column;
class ColumnListView;
class FilePanel;
class GroupBox;
class Label;
class ListView;
class Menu;
class MenuBar;
class MenuField;
class MenuItem;
class PopUpMenu;
class RadioButton;
class Row;
class ScrollView;
class StatusBar;
class TextField;
class TextView;

}  // namespace ngui::widgets

namespace beezer {

// The using directive in a header (CONVENTION.md, section "Beezer"): only
// code in Beezer's namespaces sees it, not the global namespace.
using namespace ngui;

}  // namespace beezer

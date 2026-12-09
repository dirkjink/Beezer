/*
 * Copyright (c) 2009, Ramshankar (aka Teknomancer)
 * Copyright (c) 2011, Chris Roberts
 * All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted provided that the following conditions are met:
 *
 * -> Redistributions of source code must retain the above copyright notice,
 * this list of conditions and the following disclaimer.
 * -> Redistributions in binary form must reproduce the above copyright notice,
 *    this list of conditions and the following disclaimer in the documentation
 *    and/or other materials provided with the distribution.
 * -> Neither the name of the author nor the names of its contributors may
 *    be used to endorse or promote products derived from this software without
 *    specific prior written permission.
 *
 * THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS"
 * AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE
 * IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE
 * ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDER OR CONTRIBUTORS BE
 * LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR
 * CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF
 * SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS
 * INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN
 * CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE)
 * ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE
 * POSSIBILITY OF SUCH DAMAGE.
 */

#include <beezer/add_on_window.hpp>

#include <beezer/archiver_mgr.hpp>
#include <beezer/barber_pole.hpp>
#include <beezer/beezer_string_view.hpp>
#include <beezer/bevel_view.hpp>
#include <beezer/bitmap_pool.hpp>
#include <beezer/fs_utils/fs_utils.hpp>
#include <beezer/image_loader.hpp>
#include <beezer/lang_strings.hpp>
#include <beezer/preferences.hpp>
#include <beezer/prefs_fields.hpp>
#include <beezer/ui_constants.hpp>

#include <Directory.h>  // IWYU pragma: keep, deletes a BDirectory
#include <Entry.h>
#include <OS.h>
#include <Path.h>
#include <SupportDefs.h>
#include <libbeezer/archiver.hpp>
#include <libbeezer/msg_constants.hpp>
#include <libbeezer/shared.hpp>
#include <libngui/Alert.hpp>
#include <libngui/AppDefs.hpp>
#include <libngui/Application.hpp>
#include <libngui/Button.hpp>
#include <libngui/Font.hpp>
#include <libngui/InterfaceDefs.hpp>
#include <libngui/Invoker.hpp>
#include <libngui/LayoutUtils.hpp>
#include <libngui/Menu.hpp>
#include <libngui/MenuField.hpp>
#include <libngui/MenuItem.hpp>
#include <libngui/Message.hpp>
#include <libngui/PopUpMenu.hpp>
#include <libngui/StringView.hpp>
#include <libngui/TextControl.hpp>
#include <libngui/TextSystem.hpp>
#include <libngui/TextView.hpp>
#include <libngui/View.hpp>
#include <libngui/Window.hpp>
#include <libngui/gfx/Color.hpp>
#include <libngui/gfx/Point.hpp>
#include <libngui/gfx/Rect.hpp>

#include <algorithm>
#include <cstddef>
#include <cstring>
#include <filesystem>
#include <memory>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

namespace beezer_app {

namespace {

const uint32 msg_answer_force_close = 'afcl';
const uint32 msg_create_done = 'qcdn';

// The fields of the thread's message (MsgConstants' kCancel would be ambiguous
// with NewGUI's)
const char* const archiver_field = "bzr:archiver";
const char* const cancel_flag_field = "bzr:cancel";
const char* const window_field = "bzr:window";
const char* const archive_field = "bzr:archive_path";

// B_FOLLOW_LEFT_RIGHT, B_FOLLOW_LEFT | B_FOLLOW_BOTTOM and B_FOLLOW_RIGHT |
// B_FOLLOW_BOTTOM
constexpr BResizingMode follow_left_right = {
    .horizontal = BHorizontalFollow::LeftRight,
    .vertical = BVerticalFollow::Top};
constexpr BResizingMode follow_left_right_bottom = {
    .horizontal = BHorizontalFollow::LeftRight,
    .vertical = BVerticalFollow::Bottom};
constexpr BResizingMode follow_left_bottom = {
    .horizontal = BHorizontalFollow::Left, .vertical = BVerticalFollow::Bottom};
constexpr BResizingMode follow_right_bottom = {
    .horizontal = BHorizontalFollow::Right,
    .vertical = BVerticalFollow::Bottom};

// The colors of the status line
constexpr gfx::Color sc_ready = gfx::Color::FromRgba8(0, 128, 0, 255);
constexpr gfx::Color sc_not_ready = gfx::Color::FromRgba8(0, 0, 0, 255);
constexpr gfx::Color sc_dir_missing = gfx::Color::FromRgba8(182, 0, 0, 255);
constexpr gfx::Color sc_overwrite = gfx::Color::FromRgba8(128, 0, 0, 255);
constexpr gfx::Color sc_busy = gfx::Color::FromRgba8(0, 0, 128, 255);

// The folder the paths have in common
std::filesystem::path common_folder(const std::vector<std::string>& paths) {
  std::filesystem::path common =
      std::filesystem::path(paths.front()).parent_path();
  for (const std::string& path : paths) {
    const std::filesystem::path parent =
        std::filesystem::path(path).parent_path();
    while (common.has_relative_path() &&
           std::ranges::mismatch(common, parent).in1 != common.end()) {
      common = common.parent_path();
    }
  }
  return common;
}

}  // namespace

AddOnWindow::AddOnWindow(const std::vector<std::string>& paths)
    : BWindow(gfx::Rect{.x0 = 10, .y0 = 10, .x1 = 420, .y1 = 475},
              str(s_ta_title), BWindowLook::Titled, BWindowFeel::Normal,
              BWindowFlag::NotZoomable) {
  auto add = [](BView* parent, auto view) {
    auto* raw = view.get();
    parent->AddChild(std::move(view));
    return raw;
  };

  gfx::Rect bounds = Bounds();
  auto back_view =
      std::make_unique<BevelView>(bounds, "AddOnWindow:BackView", bt_outset,
                                  kFollowAll, BViewFlag::WillDraw);
  back_view_ = back_view.get();
  back_view_->SetViewColor(background_color);
  AddChild(std::move(back_view));

  // backViewMain will hold all controls that are to be shown when files/folders
  // are really selected otherwise it will be hidden and a message like "Drop
  // files here to archive" will be shown using the alternate Back View
  back_view_main_ =
      add(back_view_, std::make_unique<BevelView>(
                          bounds.InsetByCopy(4, 2), "AddOnWindow:BackViewMain",
                          bt_no_bevel, kFollowAll, BViewFlag::WillDraw));
  back_view_main_->SetViewColor(background_color);
  const float main_width = back_view_main_->Frame().Width();

  float divider = 0;
  for (const char* label :
       {str(s_ta_archive_name), str(s_ta_archive_type), str(s_ta_password)}) {
    divider = std::max(divider, back_view_main_->StringWidth(label));
  }
  divider += 10;

  auto file_name = std::make_unique<BTextControl>(
      gfx::Rect{.x0 = ui_margin,
                .y0 = 2 * ui_margin,
                .x1 = main_width - ui_margin,
                .y1 = (2 * ui_margin) + 1},
      "AddOnWindow:fileName", str(s_ta_archive_name), "", nullptr,
      follow_left_right);
  file_name->SetModificationMessage(
      std::make_unique<BMessage>(M_FILENAME_CHANGED));
  file_name->ResizeToPreferred();
  file_name->ResizeTo(main_width - (2 * ui_margin),
                      file_name->Frame().Height());
  file_name->SetDivider(divider);
  for (const char character : {':', '*', '?'}) {
    file_name->TextView()->DisallowChar(static_cast<uint8>(character));
  }
  file_name_ = add(back_view_main_, std::move(file_name));

  // The archive types; the default one from the preferences, else the last one
  // (NewGUI port: the window's own menu, whose items come to the window)
  ark_types_ = archive_types_and_extensions();
  auto ark_type_pop_up = std::make_unique<BPopUpMenu>("");
  ark_type_pop_up_ = ark_type_pop_up.get();
  for (const auto& [type, extension] : ark_types_) {
    auto click_msg = std::make_unique<BMessage>(msg_ark_type_selected);
    (void)click_msg->AddString(text_field, extension);
    ark_type_pop_up_->AddItem(
        std::make_unique<BMenuItem>(type, std::move(click_msg)));
  }
  const float type_top = file_name_->Frame().y1 + ui_margin;
  ark_type_field_ = add(back_view_main_,
                        std::make_unique<BMenuField>(
                            gfx::Rect{.x0 = ui_margin,
                                      .y0 = type_top,
                                      .x1 = main_width,
                                      .y1 = type_top + 1},
                            "AddOnWindow:ArkTypeField", str(s_ta_archive_type),
                            std::move(ark_type_pop_up)));
  ark_type_field_->ResizeToPreferred();
  ark_type_field_->SetDivider(divider + 2);

  if (!ark_types_.empty()) {
    const std::string ark_type(prefs_misc.GetString(pf_default_ark, ""));
    BMenuItem* item =
        ark_type.empty() ? nullptr : ark_type_pop_up_->FindItem(ark_type);
    if (item == nullptr) {
      item = ark_type_pop_up_->ItemAt(ark_type_pop_up_->CountItems() - 1);
    }
    item->SetMarked(true);
    file_name_->SetText(
        ark_types_[static_cast<size_t>(ark_type_pop_up_->IndexOf(item))]
            .second);

    // Interface headache! Calculate maximum width of labels of each archiver
    // listed in the ark types field, grr!!
    for (const auto& type : ark_types_) {
      str_width_of_ark_types_ = std::max(
          str_width_of_ark_types_, back_view_main_->StringWidth(type.first));
    }
    str_width_of_ark_types_ += ark_type_field_->Divider() + 2 * ui_margin + 35;
  } else {
    // NewGUI port: the window stays, unable to create (Haiku's version closed
    // it)
    ready_mode_ = false;
    (void)BAlert::Go(
        std::make_unique<BAlert>("error", str(s_ta_fatal), str(s_ok), "", "",
                                 BButtonWidth::AsUsual, BAlertType::Stop));
  }

  const float password_top = ark_type_field_->Frame().y1 + ui_margin;
  password_ = add(back_view_main_,
                  std::make_unique<BTextControl>(
                      gfx::Rect{.x0 = ui_margin,
                                .y0 = password_top,
                                .x1 = divider + (2 * ui_margin) + 80,
                                .y1 = password_top + 1},
                      "AddOnWindow:Password", str(s_ta_password), "", nullptr));
  password_->ResizeToPreferred();
  password_->ResizeTo(divider + ui_margin + 80, password_->Frame().Height());
  password_->TextView()->HideTyping(true);
  password_->SetDivider(divider);

  FontHeight fnt_ht{};
  BFont::Plain().GetHeight(&fnt_ht);
  const float font_height = fnt_ht.ascent + fnt_ht.descent + 1;
  const float sep_top = bounds.y1 - font_height - 4;
  auto* sep_view2 =
      add(back_view_,
          std::make_unique<BevelView>(
              gfx::Rect{
                  .x0 = -1, .y0 = sep_top, .x1 = bounds.x1, .y1 = sep_top + 1},
              "AddOnWindow:sepView2", bt_inset, follow_left_right_bottom,
              BViewFlag::WillDraw));
  const float sep_bottom = sep_view2->Frame().y1;

  help_btn_ =
      add(back_view_,
          std::make_unique<BButton>(
              gfx::Rect{.x0 = ui_margin,
                        .y0 = sep_bottom - ui_margin - button_height - 4,
                        .x1 = ui_margin + button_width,
                        .y1 = sep_bottom - ui_margin - 4},
              "AddOnWindow:HelpButton", str(s_ta_help),
              std::make_unique<BMessage>(msg_addon_help), follow_left_bottom));
  create_btn_ = add(
      back_view_,
      std::make_unique<BButton>(
          gfx::Rect{.x0 = bounds.x1 - ui_margin - 4 - button_width,
                    .y0 = sep_bottom - ui_margin - button_height - 4,
                    .x1 = bounds.x1 - ui_margin - 4,
                    .y1 = sep_bottom - ui_margin - 4},
          "AddOnWindow:CreateBtn", str(s_ta_create),
          std::make_unique<BMessage>(msg_addon_create), follow_right_bottom));
  SetDefaultButton(create_btn_);
  create_btn_->SetEnabled(false);

  if (paths.empty()) {
    // No files yet: a prompt to drop them
    ready_mode_ = false;
    back_view_main_->Hide();

    const float alt_bottom =
        bounds.y1 - 2 - (2 * ui_margin + button_height + 4 + font_height + 2);
    back_view_alt_ = add(
        back_view_,
        std::make_unique<BevelView>(
            gfx::Rect{.x0 = 2, .y0 = 2, .x1 = bounds.x1 - 2, .y1 = alt_bottom},
            "AddOnWindow:BackViewAlt", bt_inset, kFollowAll,
            BViewFlag::WillDraw));
    back_view_alt_->SetViewColor(gfx::Color::FromRgba8(0, 0, 0, 255));

    auto drop_str = std::make_unique<BeezerStringView>(
        gfx::Rect{.x0 = 2 * ui_margin,
                  .y0 = 4 * ui_margin,
                  .x1 = (2 * ui_margin) + 1,
                  .y1 = (4 * ui_margin) + 1},
        "AddOnWindow:DropStr", str(s_ta_prompt_drop));
    BFont font = BFont::Bold();
    font.SetSize(BFont::Plain().Size() + 4);
    drop_str->SetFont(font);
    drop_str->set_high_color(startup_main_heading);
    drop_str->ResizeToPreferred();
    if (const std::shared_ptr<BBitmap> bmp =
            load_png(image_directory() / "Background.png")) {
      back_view_alt_->SetViewBitmap(*bmp);
      drop_str->SetViewBitmap(*bmp);
    }
    BeezerStringView* drop = add(back_view_alt_, std::move(drop_str));

    // Resize window
    ResizeTo(std::max(350.0F, drop->Frame().x1 + (2 * ui_margin) + 2),
             Frame().Height());
  }

  bounds = Bounds();
  status_str_ = add(back_view_,
                    std::make_unique<BeezerStringView>(
                        gfx::Rect{.x0 = ui_margin,
                                  .y0 = bounds.y1 - 2 - font_height,
                                  .x1 = bounds.x1 - ui_margin,
                                  .y1 = bounds.y1 - 1},
                        "AddOnWindow:StatusStr", "", follow_left_right_bottom));
  status_str_->SetViewColor(background_color);
  status_str_->SetFontSize(std::min(10.0F, BFont::Plain().Size() - 1));
  const gfx::Rect status_frame = status_str_->Frame();
  float width = 0.0F;
  float height = 0.0F;
  status_str_->GetPreferredSize(&width, &height);
  status_str_->MoveTo(
      gfx::Point{.x = status_frame.x0, .y = bounds.y1 - height + 2});
  status_str_->ResizeTo(status_frame.Width(), height - 2);
  update_status(ready_mode_ ? str(s_ta_ready) : str(s_ta_not_ready));

  // The progress: a barber pole and the file being added, shown while creating
  const float add_top = password_->Frame().y1 + ui_margin;
  add_view_ = add(back_view_main_,
                  std::make_unique<BevelView>(
                      gfx::Rect{.x0 = ui_margin,
                                .y0 = add_top,
                                .x1 = back_view_main_->Bounds().x1 - ui_margin,
                                .y1 = add_top + 1},
                      "AddOnWindow:AddView", bt_inset, follow_left_right,
                      BViewFlag::WillDraw));
  barber_pole_ =
      add(add_view_, std::make_unique<BarberPole>(
                         gfx::Rect{.x0 = ui_margin,
                                   .y0 = ui_margin,
                                   .x1 = ui_margin + 1,
                                   .y1 = ui_margin + font_height + ui_margin},
                         "AddOnWindow:BarberPole"));
  barber_pole_->ResizeToPreferred();
  const gfx::Rect pole_frame = barber_pole_->Frame();
  adding_file_str_ =
      add(add_view_, std::make_unique<BStringView>(
                         gfx::Rect{.x0 = pole_frame.x1 + ui_margin,
                                   .y0 = ui_margin + 1,
                                   .x1 = add_view_->Bounds().x1 - ui_margin,
                                   .y1 = pole_frame.y1},
                         "AddOnWindow:AddingFileStr", str(s_ta_adding),
                         follow_left_right));
  add_view_->ResizeTo(add_view_->Frame().Width(), pole_frame.y1 + ui_margin);
  add_view_->Hide();

  ResizeTo(Frame().Width(), password_->Frame().y1 + (3 * ui_margin) +
                                button_height + status_str_->Frame().Height() +
                                12);

  // Center window on-screen
  CenterOnScreen();

  // Constrain the size of the window: as wide as the buttons need, the height
  // fixed (NewGUI has no B_NOT_V_RESIZABLE, the size limits keep it)
  const float w =
      std::max((3 * ui_margin) + (2 * button_width) + 16, Bounds().Width());
  SetSizeLimits(w, kSizeUnlimited, Bounds().Height(), Bounds().Height());

  if (!paths.empty() && !ark_types_.empty()) {
    set_paths(paths);
  }

  create_archiver_and_menus();
  validate_data();
}

AddOnWindow::~AddOnWindow() {
  // NewGUI port: the application hears of it here (Haiku's Quit() told it). The
  // settings menu goes with the window's views; the archiver does not touch it.
  archiver_.reset();
  if (temp_dir_ != nullptr) {
    remove_directory(temp_dir_);
    delete temp_dir_;
  }
  (void)AppMessenger().SendMessage(M_CLOSE_ADDON);
}

std::string AddOnWindow::archive_path() const {
  return std::string(file_name_->Text());
}

bool AddOnWindow::QuitRequested() {
  // NewGUI port: the question does not wait; the window closes when the archive
  // is done (or canceled)
  if (in_progress_) {
    if (!quit_now_) {
      auto alert = std::make_unique<BAlert>(
          "Quit", str(s_force_addon_close_warning), str(s_dont_force_close),
          str(s_force_close), "", BButtonWidth::AsUsual, BAlertType::Warning);
      alert->SetShortcut(0L, keys::kEscape);
      (void)BAlert::Go(std::move(alert),
                       std::make_unique<BInvoker>(
                           std::make_unique<BMessage>(msg_answer_force_close),
                           BMessenger(this)));
      quit_now_ = true;
    }
    return false;
  }

  return BWindow::QuitRequested();
}

void AddOnWindow::MessageReceived(BMessage* message) {
  switch (message->what) {
    case BZR_UPDATE_PROGRESS: {
      BString buf = str(s_ta_adding);
      buf << std::string(message->GetString("text", "")).c_str();
      adding_file_str_->SetText(buf.String());
      (void)message->SendReply(BMessage('DUMB'));
      break;
    }

    case msg_create_done: {
      create_done(message);
      break;
    }

    case msg_addon_create: {
      if (!in_progress_) {
        start_creating();
      } else {
        // Cancel: the window closes when the thread is done
        cancel_ = true;
        create_btn_->SetEnabled(false);
        quit_now_ = true;
      }
      break;
    }

    case msg_answer_force_close: {
      if (!in_progress_) {
        (void)PostMessage(kQuitRequested);
      } else if (message->GetInt32("which", 0) == 1L) {
        cancel_ = true;
        create_btn_->SetEnabled(false);
      }
      break;
    }

    case M_FILENAME_CHANGED: {
      validate_data();
      break;
    }

    case msg_addon_help: {
      // A cry for help! we aren't very helpful but at least we can pass on the
      // message :)
      (void)AppMessenger().SendMessage(*message);
      break;
    }

    case msg_ark_type_selected: {
      replace_extension_with(
          std::string(message->GetString(text_field, "")).c_str());
      create_archiver_and_menus();
      validate_data();
      break;
    }

    case BZR_MENUITEM_SELECTED: {
      // An archiver's menu item has been toggled (we should toggle it to be
      // precise)
      toggle_archiver_menu_item(archiver_.get(), message);
      break;
    }

    case kSimpleData: {
      // Files dropped on the window, while it waits for them (NewGUI: their
      // paths in "paths")
      if (!ready_mode_ && !in_progress_ && !ark_types_.empty() &&
          message->WasDropped() && message->HasData("paths")) {
        std::vector<std::string> paths;
        for (int32 i = 0; auto value = message->FindString("paths", i); i++) {
          paths.emplace_back(*value);
        }
        if (paths.empty()) {
          break;
        }

        back_view_alt_->Hide();
        back_view_main_->Show();
        set_paths(paths);
        create_archiver_and_menus();
        validate_data();
      }
      break;
    }

    default:
      BWindow::MessageReceived(message);
      break;
  }
}

void AddOnWindow::start_creating() {
  if (archiver_ == nullptr || paths_.empty()) {
    return;
  }

  // The files relative to the folder they have in common
  const std::filesystem::path launch_dir = common_folder(paths_);
  auto data = std::make_unique<BMessage>(msg_addon_create);
  for (const std::string& path : paths_) {
    (void)data->AddString(
        path_field,
        std::filesystem::path(path).lexically_relative(launch_dir).string());
  }
  (void)data->AddString(launch_dir_field, launch_dir.string());
  (void)data->AddString(archive_field, archive_path());
  (void)data->AddPointer(archiver_field, archiver_.get());
  (void)data->AddPointer(cancel_flag_field, (const void*)&cancel_);
  (void)data->AddMessenger(window_field, BMessenger(this));

  if (password_->TextView()->TextLength() > 0) {
    archiver_->set_password(std::string(password_->Text()).c_str());
  } else {
    archiver_->set_password("");
  }

  // Deleting existing file if any
  BEntry existing(archive_path().c_str());
  if (existing.Exists()) {
    (void)existing.Remove();
  }

  cancel_ = false;
  BMessage* thread_data = data.release();
  const thread_id thread =
      spawn_thread(creator, "_creator", B_NORMAL_PRIORITY, thread_data);
  if (thread < 0) {
    delete thread_data;
    return;
  }

  in_progress_ = true;
  update_status(str(s_ta_busy));
  create_btn_->SetLabel(str(s_cancel));
  SetDefaultButton(nullptr);
  enable_controls(false);

  const float grow = add_view_->Frame().Height() + ui_margin;
  SetSizeLimits(0, kSizeUnlimited, 0, kSizeUnlimited);
  ResizeBy(0, grow);
  SetSizeLimits(
      std::max((3 * ui_margin) + (2 * button_width) + 16, Bounds().Width()),
      kSizeUnlimited, Bounds().Height(), Bounds().Height());
  adding_file_str_->SetText(str(s_ta_adding));
  barber_pole_->set_value(true, false);
  add_view_->Show();

  resume_thread(thread);
}

void AddOnWindow::create_done(const BMessage* message) {
  in_progress_ = false;
  barber_pole_->set_value(false, false);
  const status_t result = message->GetInt32(result_field, BZR_ERROR);

  // Canceled: no half archive is left (an archive of that name was removed
  // before creating)
  if (cancel_) {
    BEntry partial(archive_path().c_str());
    if (partial.Exists()) {
      (void)partial.Remove();
    }
  }

  // NewGUI port: an error keeps the window open with the error in the status
  // line (Haiku's version closed it whatever came of it)
  if (result == BZR_DONE || cancel_ || quit_now_) {
    (void)PostMessage(kQuitRequested);
    return;
  }

  add_view_->Hide();
  const float shrink = add_view_->Frame().Height() + ui_margin;
  SetSizeLimits(0, kSizeUnlimited, 0, kSizeUnlimited);
  ResizeBy(0, -shrink);
  SetSizeLimits(
      std::max((3 * ui_margin) + (2 * button_width) + 16, Bounds().Width()),
      kSizeUnlimited, Bounds().Height(), Bounds().Height());
  create_btn_->SetLabel(str(s_ta_create));
  create_btn_->SetEnabled(true);
  SetDefaultButton(create_btn_);
  enable_controls(true);
  if (archiver_ && !archiver_->supports_password()) {
    password_->SetEnabled(false);
  }
  update_status(str(s_ta_error));
}

int32 AddOnWindow::creator(void* arg) {
  // Thread that creates the archive and tells the window
  std::unique_ptr<BMessage> msg(static_cast<BMessage*>(arg));
  auto* ark = static_cast<Archiver*>(
      const_cast<void*>(msg->GetPointer(archiver_field, nullptr)));
  volatile bool* cancel = static_cast<volatile bool*>(
      const_cast<void*>(msg->GetPointer(cancel_flag_field, nullptr)));
  BMessenger window = msg->GetMessenger(window_field, BMessenger());
  BPath archive_path(std::string(msg->GetString(archive_field, "")).c_str());
  const std::string launch_dir(msg->GetString(launch_dir_field, ""));

  BMessage newly_added_paths;
  const status_t result =
      ark->create(&archive_path, launch_dir.c_str(), msg.get(),
                  &newly_added_paths, &window, cancel);

  BMessage back_message(msg_create_done);
  (void)back_message.AddInt32(result_field, result);
  (void)window.SendMessage(back_message);
  return result;
}

void AddOnWindow::enable_controls(bool enable) {
  file_name_->SetEnabled(enable);
  ark_type_field_->SetEnabled(enable);

  if (ark_settings_menu_field_ != nullptr) {
    ark_settings_menu_field_->SetEnabled(enable);
  }

  password_->SetEnabled(enable);
}

void AddOnWindow::create_archiver_and_menus() {
  if (!ready_mode_) {
    return;
  }

  if (ark_settings_menu_field_ != nullptr) {
    (void)back_view_main_->RemoveChild(ark_settings_menu_field_);
    ark_settings_menu_field_ = nullptr;
  }
  archiver_.reset();

  BMenuItem* marked = ark_type_pop_up_->FindMarked();
  if (marked == nullptr) {
    return;
  }

  status_t result = 0;
  archiver_.reset(new_archiver(marked->Label().c_str(), true, &result));
  if (result != BZR_DONE) {
    archiver_.reset();
    password_->SetEnabled(false);
    return;
  }

  archiver_->set_icon_list(glob_bitmap_pool->icon_list);
  archiver_->set_settings_directory_path(settings_directory());
  if (archiver_->needs_temp_directory()) {
    if (temp_dir_ == nullptr) {
      temp_dir_path_ = create_temp_directory(nullptr, &temp_dir_, true);
    }
    archiver_->set_temp_directory_path(temp_dir_path_.String());
  }
  archiver_->load_settings_menu();

  // The archiver's settings beside its type (NewGUI port: the field owns the
  // menu, the archiver still reads it)
  if (std::unique_ptr<BMenu> settings_menu =
          archiver_->release_settings_menu()) {
    const gfx::Rect type_frame = ark_type_field_->Frame();
    auto field = std::make_unique<BMenuField>(
        gfx::Rect{.x0 = str_width_of_ark_types_,
                  .y0 = type_frame.y0,
                  .x1 = back_view_main_->Bounds().x1 - ui_margin,
                  .y1 = type_frame.y0 + 1},
        "AddOnWindow:ArkSettingsMenuField", str(s_ta_settings),
        std::move(settings_menu));
    field->ResizeToPreferred();
    field->SetDivider(back_view_main_->StringWidth(str(s_ta_settings)) + 10);
    ark_settings_menu_field_ = field.get();
    back_view_main_->AddChild(std::move(field));
  }

  if (archiver_->supports_password()) {
    password_->SetEnabled(true);
  } else {
    password_->SetEnabled(false);
    password_->SetText("");
  }
}

bool AddOnWindow::replace_extension_with(const char* new_ext) {
  int32 start = 0;
  int32 end = 0;
  BTextView* file_name_view = file_name_->TextView();
  file_name_view->GetSelection(&start, &end);

  const std::string existing_name(file_name_->Text());
  bool replaced_ext = false;

  // The longest extension the name ends with (".tar.gz" before ".gz")
  const std::string* found = nullptr;
  for (const auto& type : ark_types_) {
    const std::string& extension = type.second;
    if (existing_name.size() >= extension.size() &&
        existing_name.ends_with(extension) &&
        (found == nullptr || extension.size() > found->size())) {
      found = &extension;
    }
  }

  std::string new_name = existing_name;
  if (found != nullptr) {
    new_name.replace(new_name.size() - found->size(), found->size(), new_ext);
    replaced_ext = true;
  } else {
    new_name += new_ext;
  }

  file_name_->SetText(new_name);
  file_name_view->Select(start, end);
  return replaced_ext;
}

void AddOnWindow::update_status(const char* text) {
  if (strcmp(text, str(s_ta_overwrite)) == 0) {
    status_str_->set_high_color(sc_overwrite);
  } else if (strcmp(text, str(s_ta_ready)) == 0) {
    status_str_->set_high_color(sc_ready);
  } else if (strcmp(text, str(s_ta_dir_missing)) == 0 ||
             strcmp(text, str(s_ta_error)) == 0) {
    status_str_->set_high_color(sc_dir_missing);
  } else if (strcmp(text, str(s_ta_busy)) == 0) {
    status_str_->set_high_color(sc_busy);
  } else {
    status_str_->set_high_color(sc_not_ready);
  }

  status_str_->set_text(text);
}

void AddOnWindow::validate_data() {
  if (in_progress_) {
    return;
  }

  bool valid = true;
  if (ready_mode_) {
    const BEntry entry(archive_path().c_str(), false);
    if (entry.Exists()) {
      update_status(str(s_ta_overwrite));
    } else {
      update_status(str(s_ta_ready));
    }

    // The folder of the archive must be there, given by a full path (NewGUI
    // port: the root folder too, which Haiku's version took for a missing one)
    const std::string name = archive_path();
    const std::filesystem::path archive_path(name);
    archive_dir_path_ = archive_path.parent_path().c_str();
    const bool bad_name =
        !archive_path.is_absolute() || !archive_path.has_filename() ||
        name.find("//") !=
            std::string::npos;  // error as it is like /boot//a.zip

    const BEntry dir_entry(archive_dir_path_.String(), false);
    if (bad_name || !dir_entry.Exists() || !dir_entry.IsDirectory()) {
      update_status(str(s_ta_dir_missing));
      valid = false;
    }

    if (archiver_ == nullptr) {
      valid = false;
    }
  } else {
    valid = false;
    if (!ark_types_.empty()) {
      update_status(str(s_ta_not_ready));
    }
  }

  create_btn_->SetEnabled(ready_mode_ && valid);
}

void AddOnWindow::set_paths(const std::vector<std::string>& paths) {
  // It is now in ready mode
  paths_.clear();
  for (const std::string& path : paths) {
    std::error_code error;
    const std::filesystem::path absolute =
        std::filesystem::absolute(path, error);
    std::string normal =
        (error ? std::filesystem::path(path) : absolute.lexically_normal())
            .string();
    while (normal.size() > 1 && normal.back() == '/') {
      normal.pop_back();
    }
    paths_.push_back(normal);
  }
  archive_dir_path_ = common_folder(paths_).c_str();

  // One file: its name with the extension; more: "Archive" in their folder
  if (paths_.size() == 1) {
    file_name_->SetText(paths_.front());
  } else {
    BString buf = archive_dir_path_;
    if (buf != "/") {
      buf << "/";
    }
    buf << "Archive";
    file_name_->SetText(buf.String());
  }

  BMenuItem* marked = ark_type_pop_up_->FindMarked();
  const int32 index =
      (marked != nullptr) ? ark_type_pop_up_->IndexOf(marked) : 0;
  replace_extension_with(ark_types_[static_cast<size_t>(index)].second.c_str());
  ready_mode_ = true;
}

}  // namespace beezer_app

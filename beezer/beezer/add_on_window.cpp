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
#include <beezer/local_utils.hpp>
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
#include <libngui/app_defs.hpp>
#include <libngui/application.hpp>
#include <libngui/gfx/color.hpp>
#include <libngui/gfx/point.hpp>
#include <libngui/gfx/rect.hpp>
#include <libngui/interface_defs.hpp>
#include <libngui/invoker.hpp>
#include <libngui/layout/layout_utils.hpp>
#include <libngui/message.hpp>
#include <libngui/text/font.hpp>
#include <libngui/text/text_system.hpp>
#include <libngui/view.hpp>
#include <libngui/widgets/alert.hpp>
#include <libngui/widgets/button.hpp>
#include <libngui/widgets/label.hpp>
#include <libngui/widgets/menu.hpp>
#include <libngui/widgets/menu_field.hpp>
#include <libngui/widgets/menu_item.hpp>
#include <libngui/widgets/pop_up_menu.hpp>
#include <libngui/widgets/text_field.hpp>
#include <libngui/widgets/text_view.hpp>
#include <libngui/window.hpp>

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
constexpr ResizingMode follow_left_right = {
    .horizontal = HorizontalFollow::left_right,
    .vertical = VerticalFollow::top};
constexpr ResizingMode follow_left_right_bottom = {
    .horizontal = HorizontalFollow::left_right,
    .vertical = VerticalFollow::bottom};
constexpr ResizingMode follow_left_bottom = {
    .horizontal = HorizontalFollow::left, .vertical = VerticalFollow::bottom};
constexpr ResizingMode follow_right_bottom = {
    .horizontal = HorizontalFollow::right, .vertical = VerticalFollow::bottom};

// The colors of the status line
constexpr gfx::Color sc_ready = gfx::Color::from_rgba8(0, 128, 0, 255);
constexpr gfx::Color sc_not_ready = gfx::Color::from_rgba8(0, 0, 0, 255);
constexpr gfx::Color sc_dir_missing = gfx::Color::from_rgba8(182, 0, 0, 255);
constexpr gfx::Color sc_overwrite = gfx::Color::from_rgba8(128, 0, 0, 255);
constexpr gfx::Color sc_busy = gfx::Color::from_rgba8(0, 0, 128, 255);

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
    : Window(gfx::Rect{10, 10, 420, 475}, str(s_ta_title), WindowLook::titled,
             WindowFeel::normal, WindowFlag::not_zoomable) {
  auto add = [](View* parent, auto view) {
    auto* raw = view.get();
    parent->add_child(std::move(view));
    return raw;
  };

  gfx::Rect window_bounds = bounds();
  auto back_view =
      std::make_unique<BevelView>(window_bounds, "AddOnWindow:BackView",
                                  bt_outset, follow_all, ViewFlag::will_draw);
  back_view_ = back_view.get();
  back_view_->set_view_color(background_color);
  add_child(std::move(back_view));

  // backViewMain will hold all controls that are to be shown when files/folders
  // are really selected otherwise it will be hidden and a message like "Drop
  // files here to archive" will be shown using the alternate Back View
  back_view_main_ = add(back_view_, std::make_unique<BevelView>(
                                        window_bounds.inset_by_copy(4, 2),
                                        "AddOnWindow:BackViewMain", bt_no_bevel,
                                        follow_all, ViewFlag::will_draw));
  back_view_main_->set_view_color(background_color);
  const float main_width = back_view_main_->frame().width();

  float divider = 0;
  for (const char* label :
       {str(s_ta_archive_name), str(s_ta_archive_type), str(s_ta_password)}) {
    divider = std::max(divider, back_view_main_->string_width(label));
  }
  divider += 10;

  auto file_name = std::make_unique<widgets::TextField>(
      gfx::Rect{ui_margin, 2 * ui_margin, main_width - ui_margin,
                (2 * ui_margin) + 1},
      "AddOnWindow:fileName", str(s_ta_archive_name), "", nullptr,
      follow_left_right);
  file_name->set_modification_message(
      std::make_unique<Message>(msg_filename_changed));
  file_name->resize_to_preferred();
  file_name->resize_to(main_width - (2 * ui_margin),
                       file_name->frame().height());
  file_name->set_divider(divider);
  for (const char character : {':', '*', '?'}) {
    file_name->text_view()->disallow_char(static_cast<uint8>(character));
  }
  file_name_ = add(back_view_main_, std::move(file_name));

  // The archive types; the default one from the preferences, else the last one
  // (NewGUI port: the window's own menu, whose items come to the window)
  ark_types_ = archive_types_and_extensions();
  auto ark_type_pop_up = std::make_unique<widgets::PopUpMenu>("");
  ark_type_pop_up_ = ark_type_pop_up.get();
  for (const auto& [type, extension] : ark_types_) {
    auto click_msg = std::make_unique<Message>(msg_ark_type_selected);
    (void)click_msg->add_string(text_field, extension);
    ark_type_pop_up_->add_item(
        std::make_unique<widgets::MenuItem>(type, std::move(click_msg)));
  }
  const float type_top = file_name_->frame().y1 + ui_margin;
  ark_type_field_ =
      add(back_view_main_,
          std::make_unique<widgets::MenuField>(
              gfx::Rect{ui_margin, type_top, main_width, type_top + 1},
              "AddOnWindow:ArkTypeField", str(s_ta_archive_type),
              std::move(ark_type_pop_up)));
  ark_type_field_->resize_to_preferred();
  ark_type_field_->set_divider(divider + 2);

  if (!ark_types_.empty()) {
    const std::string ark_type(prefs_misc().get_string(pf_default_ark, ""));
    widgets::MenuItem* item =
        ark_type.empty() ? nullptr : ark_type_pop_up_->find_item(ark_type);
    if (item == nullptr) {
      item = ark_type_pop_up_->item_at(ark_type_pop_up_->count_items() - 1);
    }
    item->set_marked(true);
    file_name_->set_text(
        ark_types_[static_cast<size_t>(ark_type_pop_up_->index_of(item))]
            .second);

    // Interface headache! Calculate maximum width of labels of each archiver
    // listed in the ark types field, grr!!
    for (const auto& type : ark_types_) {
      str_width_of_ark_types_ = std::max(
          str_width_of_ark_types_, back_view_main_->string_width(type.first));
    }
    str_width_of_ark_types_ += ark_type_field_->divider() + 2 * ui_margin + 35;
  } else {
    // NewGUI port: the window stays, unable to create (Haiku's version closed
    // it)
    ready_mode_ = false;
    (void)widgets::Alert::go(std::make_unique<widgets::Alert>(
        "error", str(s_ta_fatal), str(s_ok), "", "", ButtonWidth::as_usual,
        widgets::AlertType::stop));
  }

  const float password_top = ark_type_field_->frame().y1 + ui_margin;
  password_ =
      add(back_view_main_,
          std::make_unique<widgets::TextField>(
              gfx::Rect{ui_margin, password_top, divider + (2 * ui_margin) + 80,
                        password_top + 1},
              "AddOnWindow:Password", str(s_ta_password), "", nullptr));
  password_->resize_to_preferred();
  password_->resize_to(divider + ui_margin + 80, password_->frame().height());
  password_->text_view()->hide_typing(true);
  password_->set_divider(divider);

  text::FontHeight fnt_ht{};
  text::Font::plain().get_height(&fnt_ht);
  const float font_height = fnt_ht.ascent + fnt_ht.descent + 1;
  const float sep_top = window_bounds.y1 - font_height - 4;
  auto* sep_view2 =
      add(back_view_, std::make_unique<BevelView>(
                          gfx::Rect{-1, sep_top, window_bounds.x1, sep_top + 1},
                          "AddOnWindow:sepView2", bt_inset,
                          follow_left_right_bottom, ViewFlag::will_draw));
  const float sep_bottom = sep_view2->frame().y1;

  help_btn_ =
      add(back_view_,
          std::make_unique<widgets::Button>(
              gfx::Rect{ui_margin, sep_bottom - ui_margin - button_height - 4,
                        ui_margin + button_width, sep_bottom - ui_margin - 4},
              "AddOnWindow:HelpButton", str(s_ta_help),
              std::make_unique<Message>(msg_addon_help), follow_left_bottom));
  create_btn_ = add(
      back_view_,
      std::make_unique<widgets::Button>(
          gfx::Rect{window_bounds.x1 - ui_margin - 4 - button_width,
                    sep_bottom - ui_margin - button_height - 4,
                    window_bounds.x1 - ui_margin - 4,
                    sep_bottom - ui_margin - 4},
          "AddOnWindow:CreateBtn", str(s_ta_create),
          std::make_unique<Message>(msg_addon_create), follow_right_bottom));
  set_default_button(create_btn_);
  create_btn_->set_enabled(false);

  if (paths.empty()) {
    // No files yet: a prompt to drop them
    ready_mode_ = false;
    back_view_main_->hide();

    const float alt_bottom =
        window_bounds.y1 - 2 -
        (2 * ui_margin + button_height + 4 + font_height + 2);
    back_view_alt_ =
        add(back_view_, std::make_unique<BevelView>(
                            gfx::Rect{2, 2, window_bounds.x1 - 2, alt_bottom},
                            "AddOnWindow:BackViewAlt", bt_inset, follow_all,
                            ViewFlag::will_draw));
    back_view_alt_->set_view_color(gfx::Color::from_rgba8(0, 0, 0, 255));

    auto drop_str = std::make_unique<BeezerStringView>(
        gfx::Rect{2 * ui_margin, 4 * ui_margin, (2 * ui_margin) + 1,
                  (4 * ui_margin) + 1},
        "AddOnWindow:DropStr", str(s_ta_prompt_drop));
    text::Font font = text::Font::bold();
    font.set_size(text::Font::plain().size() + 4);
    drop_str->set_font(font);
    drop_str->set_high_color(startup_main_heading);
    drop_str->resize_to_preferred();
    if (const std::shared_ptr<gfx::Bitmap> bmp =
            load_png(image_directory() / "Background.png")) {
      back_view_alt_->set_view_bitmap(*bmp);
      drop_str->set_view_bitmap(*bmp);
    }
    BeezerStringView* drop = add(back_view_alt_, std::move(drop_str));

    // Resize window
    resize_to(std::max(350.0F, drop->frame().x1 + (2 * ui_margin) + 2),
              frame().height());
  }

  window_bounds = bounds();
  status_str_ =
      add(back_view_,
          std::make_unique<BeezerStringView>(
              gfx::Rect{ui_margin, window_bounds.y1 - 2 - font_height,
                        window_bounds.x1 - ui_margin, window_bounds.y1 - 1},
              "AddOnWindow:StatusStr", "", follow_left_right_bottom));
  status_str_->set_view_color(background_color);
  status_str_->set_font_size(std::min(10.0F, text::Font::plain().size() - 1));
  const gfx::Rect status_frame = status_str_->frame();
  float width = 0.0F;
  float height = 0.0F;
  status_str_->get_preferred_size(&width, &height);
  status_str_->move_to(
      gfx::Point{status_frame.x0, window_bounds.y1 - height + 2});
  status_str_->resize_to(status_frame.width(), height - 2);
  update_status(ready_mode_ ? str(s_ta_ready) : str(s_ta_not_ready));

  // The progress: a barber pole and the file being added, shown while creating
  const float add_top = password_->frame().y1 + ui_margin;
  add_view_ =
      add(back_view_main_,
          std::make_unique<BevelView>(
              gfx::Rect{ui_margin, add_top,
                        back_view_main_->bounds().x1 - ui_margin, add_top + 1},
              "AddOnWindow:AddView", bt_inset, follow_left_right,
              ViewFlag::will_draw));
  barber_pole_ =
      add(add_view_, std::make_unique<BarberPole>(
                         gfx::Rect{ui_margin, ui_margin, ui_margin + 1,
                                   ui_margin + font_height + ui_margin},
                         "AddOnWindow:BarberPole"));
  barber_pole_->resize_to_preferred();
  const gfx::Rect pole_frame = barber_pole_->frame();
  adding_file_str_ = add(
      add_view_,
      std::make_unique<widgets::Label>(
          gfx::Rect{pole_frame.x1 + ui_margin, ui_margin + 1,
                    add_view_->bounds().x1 - ui_margin, pole_frame.y1},
          "AddOnWindow:AddingFileStr", str(s_ta_adding), follow_left_right));
  add_view_->resize_to(add_view_->frame().width(), pole_frame.y1 + ui_margin);
  add_view_->hide();

  resize_to(frame().width(), password_->frame().y1 + (3 * ui_margin) +
                                 button_height + status_str_->frame().height() +
                                 12);

  // Center window on-screen
  center_on_screen();

  // Constrain the size of the window: as wide as the buttons need, the height
  // fixed (NewGUI has no B_NOT_V_RESIZABLE, the size limits keep it)
  const float w =
      std::max((3 * ui_margin) + (2 * button_width) + 16, bounds().width());
  set_size_limits(w, layout::size_unlimited, bounds().height(),
                  bounds().height());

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
  (void)app_messenger().send_message(msg_close_addon);
}

std::string AddOnWindow::archive_path() const {
  return std::string(file_name_->text());
}

bool AddOnWindow::quit_requested() {
  // NewGUI port: the question does not wait; the window closes when the archive
  // is done (or canceled)
  if (in_progress_) {
    if (!quit_now_) {
      auto alert = std::make_unique<widgets::Alert>(
          "Quit", str(s_force_addon_close_warning), str(s_dont_force_close),
          str(s_force_close), "", ButtonWidth::as_usual,
          widgets::AlertType::warning);
      alert->set_shortcut(0L, keys::escape);
      (void)widgets::Alert::go(
          std::move(alert),
          std::make_unique<Invoker>(
              std::make_unique<Message>(msg_answer_force_close),
              Messenger(this)));
      quit_now_ = true;
    }
    return false;
  }

  return Window::quit_requested();
}

void AddOnWindow::message_received(Message* message) {
  switch (message->what) {
    case bzr_update_progress: {
      BString buf = str(s_ta_adding);
      buf << std::string(message->get_string("text", "")).c_str();
      adding_file_str_->set_text(buf.String());
      (void)message->send_reply(Message('DUMB'));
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
        create_btn_->set_enabled(false);
        quit_now_ = true;
      }
      break;
    }

    case msg_answer_force_close: {
      if (!in_progress_) {
        (void)post_message(msg_quit_requested);
      } else if (message->get_int32("which", 0) == 1L) {
        cancel_ = true;
        create_btn_->set_enabled(false);
      }
      break;
    }

    case msg_filename_changed: {
      validate_data();
      break;
    }

    case msg_addon_help: {
      // A cry for help! we aren't very helpful but at least we can pass on the
      // message :)
      (void)app_messenger().send_message(*message);
      break;
    }

    case msg_ark_type_selected: {
      replace_extension_with(
          std::string(message->get_string(text_field, "")).c_str());
      create_archiver_and_menus();
      validate_data();
      break;
    }

    case bzr_menuitem_selected: {
      // An archiver's menu item has been toggled (we should toggle it to be
      // precise)
      toggle_archiver_menu_item(archiver_.get(), message);
      break;
    }

    case msg_simple_data: {
      // Files dropped on the window, while it waits for them (NewGUI: their
      // paths in "paths")
      if (!ready_mode_ && !in_progress_ && !ark_types_.empty() &&
          message->was_dropped() && message->has_data("paths")) {
        std::vector<std::string> paths;
        for (int32 i = 0; auto value = message->find_string("paths", i); i++) {
          paths.emplace_back(*value);
        }
        if (paths.empty()) {
          break;
        }

        back_view_alt_->hide();
        back_view_main_->show();
        set_paths(paths);
        create_archiver_and_menus();
        validate_data();
      }
      break;
    }

    default:
      Window::message_received(message);
      break;
  }
}

void AddOnWindow::start_creating() {
  if (archiver_ == nullptr || paths_.empty()) {
    return;
  }

  // The files relative to the folder they have in common
  const std::filesystem::path launch_dir = common_folder(paths_);
  auto data = std::make_unique<Message>(msg_addon_create);
  for (const std::string& path : paths_) {
    (void)data->add_string(
        path_field,
        std::filesystem::path(path).lexically_relative(launch_dir).string());
  }
  (void)data->add_string(launch_dir_field, launch_dir.string());
  (void)data->add_string(archive_field, archive_path());
  (void)data->add_pointer(archiver_field, archiver_.get());
  (void)data->add_pointer(cancel_flag_field, (const void*)&cancel_);
  (void)data->add_messenger(window_field, Messenger(this));

  if (password_->text_view()->text_length() > 0) {
    archiver_->set_password(std::string(password_->text()).c_str());
  } else {
    archiver_->set_password("");
  }

  // Deleting existing file if any
  BEntry existing(archive_path().c_str());
  if (existing.Exists()) {
    (void)existing.Remove();
  }

  cancel_ = false;
  Message* thread_data = data.release();
  const thread_id thread =
      spawn_thread(creator, "_creator", B_NORMAL_PRIORITY, thread_data);
  if (thread < 0) {
    delete thread_data;
    return;
  }

  in_progress_ = true;
  update_status(str(s_ta_busy));
  create_btn_->set_label(str(s_cancel));
  set_default_button(nullptr);
  enable_controls(false);

  const float grow = add_view_->frame().height() + ui_margin;
  set_size_limits(0, layout::size_unlimited, 0, layout::size_unlimited);
  resize_by(0, grow);
  set_size_limits(
      std::max((3 * ui_margin) + (2 * button_width) + 16, bounds().width()),
      layout::size_unlimited, bounds().height(), bounds().height());
  adding_file_str_->set_text(str(s_ta_adding));
  barber_pole_->set_value(true, false);
  add_view_->show();

  resume_thread(thread);
}

void AddOnWindow::create_done(const Message* message) {
  in_progress_ = false;
  barber_pole_->set_value(false, false);
  const status_t result = message->get_int32(result_field, bzr_error);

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
  if (result == bzr_done || cancel_ || quit_now_) {
    (void)post_message(msg_quit_requested);
    return;
  }

  add_view_->hide();
  const float shrink = add_view_->frame().height() + ui_margin;
  set_size_limits(0, layout::size_unlimited, 0, layout::size_unlimited);
  resize_by(0, -shrink);
  set_size_limits(
      std::max((3 * ui_margin) + (2 * button_width) + 16, bounds().width()),
      layout::size_unlimited, bounds().height(), bounds().height());
  create_btn_->set_label(str(s_ta_create));
  create_btn_->set_enabled(true);
  set_default_button(create_btn_);
  enable_controls(true);
  if (archiver_ && !archiver_->supports_password()) {
    password_->set_enabled(false);
  }
  update_status(str(s_ta_error));
}

int32 AddOnWindow::creator(void* arg) {
  // Thread that creates the archive and tells the window
  std::unique_ptr<Message> msg(static_cast<Message*>(arg));
  auto* ark = message_pointer<Archiver>(*msg, archiver_field);
  volatile bool* cancel =
      message_pointer<volatile bool>(*msg, cancel_flag_field);
  Messenger window = msg->get_messenger(window_field, Messenger());
  BPath archive_path(std::string(msg->get_string(archive_field, "")).c_str());
  const std::string launch_dir(msg->get_string(launch_dir_field, ""));

  Message newly_added_paths;
  const status_t result =
      ark->create(&archive_path, launch_dir.c_str(), msg.get(),
                  &newly_added_paths, &window, cancel);

  Message back_message(msg_create_done);
  (void)back_message.add_int32(result_field, result);
  (void)window.send_message(back_message);
  return result;
}

void AddOnWindow::enable_controls(bool enable) {
  file_name_->set_enabled(enable);
  ark_type_field_->set_enabled(enable);

  if (ark_settings_menu_field_ != nullptr) {
    ark_settings_menu_field_->set_enabled(enable);
  }

  password_->set_enabled(enable);
}

void AddOnWindow::create_archiver_and_menus() {
  if (!ready_mode_) {
    return;
  }

  if (ark_settings_menu_field_ != nullptr) {
    (void)back_view_main_->remove_child(ark_settings_menu_field_);
    ark_settings_menu_field_ = nullptr;
  }
  archiver_.reset();

  widgets::MenuItem* marked = ark_type_pop_up_->find_marked();
  if (marked == nullptr) {
    return;
  }

  status_t result = 0;
  archiver_.reset(new_archiver(marked->label().c_str(), true, &result));
  if (result != bzr_done) {
    archiver_.reset();
    password_->set_enabled(false);
    return;
  }

  archiver_->set_icon_list(BitmapPool::current()->icon_list);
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
  if (std::unique_ptr<widgets::Menu> settings_menu =
          archiver_->release_settings_menu()) {
    const gfx::Rect type_frame = ark_type_field_->frame();
    auto field = std::make_unique<widgets::MenuField>(
        gfx::Rect{str_width_of_ark_types_, type_frame.y0,
                  back_view_main_->bounds().x1 - ui_margin, type_frame.y0 + 1},
        "AddOnWindow:ArkSettingsMenuField", str(s_ta_settings),
        std::move(settings_menu));
    field->resize_to_preferred();
    field->set_divider(back_view_main_->string_width(str(s_ta_settings)) + 10);
    ark_settings_menu_field_ = field.get();
    back_view_main_->add_child(std::move(field));
  }

  if (archiver_->supports_password()) {
    password_->set_enabled(true);
  } else {
    password_->set_enabled(false);
    password_->set_text("");
  }
}

bool AddOnWindow::replace_extension_with(const char* new_ext) {
  int32 start = 0;
  int32 end = 0;
  widgets::TextView* file_name_view = file_name_->text_view();
  file_name_view->get_selection(&start, &end);

  const std::string existing_name(file_name_->text());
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

  file_name_->set_text(new_name);
  file_name_view->select(start, end);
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

  create_btn_->set_enabled(ready_mode_ && valid);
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
    file_name_->set_text(paths_.front());
  } else {
    BString buf = archive_dir_path_;
    if (buf != "/") {
      buf << "/";
    }
    buf << "Archive";
    file_name_->set_text(buf.String());
  }

  widgets::MenuItem* marked = ark_type_pop_up_->find_marked();
  const int32 index =
      (marked != nullptr) ? ark_type_pop_up_->index_of(marked) : 0;
  replace_extension_with(ark_types_[static_cast<size_t>(index)].second.c_str());
  ready_mode_ = true;
}

}  // namespace beezer_app

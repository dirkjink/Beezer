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

#pragma once

#include <beezer/namespaces.hpp>

#include <String.h>
#include <SupportDefs.h>
#include <libbeezer/newgui.hpp>
#include <libngui/message.hpp>
#include <libngui/messenger.hpp>

#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <sys/types.h>

namespace beezer_app {

const int64 half_kb_size = 512;
const int64 kb_size = 1024;
const int64 mb_size = 1048576;
const int64 gb_size = 1073741824;
const int64 tb_size = gb_size * kb_size;

// NewGUI port: opening files and folders goes to the desktop (xdg-open) instead
// of Haiku's roster and Tracker; "open with" asks the desktop's own chooser
// where there is one (it is xdg-open as well elsewhere). The application's
// resources (ResBitmap()) are files now (BitmapPool, ImageLoader).
bool open_entry(const char* temp_dir_path, const char* entry_path,
                bool open_with);
// Starts the program args[0], searched in PATH, with the arguments args; its
// process, or nothing if it did not start
std::optional<pid_t> spawn_program(std::vector<std::string> args);
void open_with_desktop(const char* path);
void open_folder(const char* path);
BString comma_format_string(off_t num);
BString locale_string_from_bytes(int64 val);
int64 bytes_from_string(const char* text);
void set_target_for_menu_recursive(widgets::Menu* menu,
                                   const Messenger& target);

// The pointer field \a name of \a message as a T*, nullptr if it has none.
// NewGUI's Message keeps pointers as const void* (Haiku's as void*), while
// Beezer passes objects for changing in messages, such as an archiver or the
// cancel flag of a thread.
template <typename T>
T* message_pointer(const Message& message, std::string_view name) {
  // NOLINTNEXTLINE(cppcoreguidelines-pro-type-const-cast): see above
  return static_cast<T*>(const_cast<void*>(message.get_pointer(name, nullptr)));
}

}  // namespace beezer_app

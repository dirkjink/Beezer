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

#include <beezer/local_utils.hpp>

#include <beezer/lang_strings.hpp>

#include <Entry.h>
#include <Path.h>
#include <String.h>
#include <SupportDefs.h>
#include <libngui/Menu.hpp>
#include <libngui/MenuItem.hpp>
#include <libngui/Messenger.hpp>

#include <array>
#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <optional>
#include <string>
#include <thread>
#include <vector>

#include <fcntl.h>
#include <spawn.h>
#include <sys/wait.h>
#include <unistd.h>

namespace beezer_app {

namespace {

// Lets the process run on its own; a thread waits for it, so that no zombie is
// left
void reap_detached(pid_t pid) {
  std::thread([pid]() {
    int status = 0;
    while (waitpid(pid, &status, 0) < 0 && errno == EINTR) {
      ;
    }
  }).detach();
}

// Starts \a program with \a argument and lets it run on its own
bool start_detached(const char* program, const char* argument) {
  const std::optional<pid_t> pid = spawn_program({program, argument});
  if (!pid) {
    return false;
  }
  reap_detached(*pid);
  return true;
}

}  // namespace

std::optional<pid_t> spawn_program(std::vector<std::string> args) {
  // posix_spawnp() takes the arguments as char*, though it changes none of
  // them: they point into args, the function's own copy
  std::vector<char*> argv;
  argv.reserve(args.size() + 1);
  for (std::string& arg : args) {
    argv.push_back(arg.data());
  }
  argv.push_back(nullptr);

  pid_t pid = -1;
  if (argv[0] == nullptr || posix_spawnp(&pid, argv[0], nullptr, nullptr,
                                         argv.data(), environ) != 0) {
    return std::nullopt;
  }
  return pid;
}

bool open_entry(const char* temp_dir_path, const char* entry_path,
                bool open_with) {
  BString extracted_file_path;
  extracted_file_path << temp_dir_path << "/";
  extracted_file_path << entry_path;

  const BEntry entry(extracted_file_path.String());
  if (!entry.Exists()) {
    return false;
  }

  BPath path_of_entry;
  entry.GetPath(&path_of_entry);

  // Take appropriate action, either open/open with...
  if (!open_with) {
    return start_detached("xdg-open", path_of_entry.Path());
  }

  open_with_desktop(path_of_entry.Path());
  return true;
}

void open_with_desktop(const char* path) {
  // GNOME's chooser of applications (gio open --ask); without gio the default
  // application
  if (const std::optional<pid_t> pid =
          spawn_program({"gio", "open", "--ask", path})) {
    reap_detached(*pid);
  } else {
    start_detached("xdg-open", path);
  }
}

void open_folder(const char* path) {
  const BEntry entry(path);
  if (entry.Exists()) {
    start_detached("xdg-open", path);
  }
}

BString comma_format_string(off_t num) {
  // Taken from OpenTracker iirc.
  // Eg; if num is 2500 then its "2,500" is returned
  std::array<char, 256> num_str{};
  snprintf(num_str.data(), sizeof(num_str), "%lld", (long long)num);
  const size_t length = strlen(num_str.data());
  BString bytes;
  if (length >= 4) {
    size_t chars_till_comma = length % 3;
    if (chars_till_comma == 0) {
      chars_till_comma = 3;
    }

    size_t number_index = 0;
    while (num_str[number_index] != 0) {
      bytes += num_str[number_index++];
      if (--chars_till_comma == 0 && (num_str[number_index] != 0)) {
        bytes += ',';
        chars_till_comma = 3;
      }
    }
  } else {
    bytes = num_str.data();
  }

  return bytes;
}

int64 bytes_from_string(const char* text) {
  if (text == nullptr) {
    return 0;
  }

  // Converts string to bytes, "text" needs to be 10.2 KB or 2 MB etc.
  char* end = nullptr;
  double val = strtod(text, &end);       // Bytes
  if (strstr(text, "KiB") != nullptr) {  // KB
    val *= kb_size;
  } else if (strstr(text, "MiB") != nullptr) {  // MB
    val *= mb_size;
  } else if (strstr(text, "GiB") != nullptr) {  // GB
    val *= gb_size;
  } else if (strstr(text, "TiB") != nullptr) {  // TB
    val *= tb_size;
  }

  return (int64)val;
}

BString locale_string_from_bytes(int64 v) {
  BString text;
  if (v > -1) {
    std::array<char, 50> buf{};
    if (v > (1024LL * 1024LL * 1024LL * 1024LL)) {
      snprintf(buf.data(), sizeof(buf), "%.2f %s",
               ((double)v) / (1024LL * 1024LL * 1024LL * 1024LL),
               str(s_prefix_tb));
    } else if (v > (1024LL * 1024LL * 1024LL)) {
      snprintf(buf.data(), sizeof(buf), "%.2f %s",
               ((double)v) / (1024LL * 1024LL * 1024LL), str(s_prefix_gb));
    } else if (v > (1024LL * 1024LL)) {
      snprintf(buf.data(), sizeof(buf), "%.2f %s",
               ((double)v) / (1024LL * 1024LL), str(s_prefix_mb));
    } else if (v > (1024LL)) {
      snprintf(buf.data(), sizeof(buf), "%.2f %s", ((double)v) / 1024LL,
               str(s_prefix_kb));
    } else {
      snprintf(buf.data(), sizeof(buf), "%lld %s", (long long)v,
               str(s_prefix_bytes));
    }

    text = buf.data();
  } else {
    text = "-";
  }

  return text;
}

void set_target_for_menu_recursive(BMenu* menu, const BMessenger& target) {
  // Sets the target of all items of the menu and of its submenus; the menus
  // still to do wait in a list (in place of a recursion)
  std::vector<BMenu*> menus{menu};
  while (!menus.empty()) {
    BMenu* current = menus.back();
    menus.pop_back();
    current->SetTargetForItems(target);
    for (int32 i = 0; i < current->CountItems(); i++) {
      if (BMenu* submenu = current->ItemAt(i)->Submenu()) {
        menus.push_back(submenu);
      }
    }
  }
}

}  // namespace beezer_app

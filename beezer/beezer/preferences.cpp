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

#include <beezer/preferences.hpp>

#include <Directory.h>
#include <Entry.h>
#include <Errors.h>
#include <File.h>
#include <Path.h>
#include <StorageDefs.h>
#include <String.h>
#include <SupportDefs.h>
#include <libngui/gfx/color.hpp>

#include <cmath>
#include <cstddef>
#include <cstdio>
#include <utility>
#include <vector>

#include <fcntl.h>

namespace beezer_app {

Preferences& prefs_colors() {
  static Preferences prefs;
  return prefs;
}

Preferences& prefs_paths() {
  static Preferences prefs;
  return prefs;
}

Preferences& prefs_extract() {
  static Preferences prefs;
  return prefs;
}

Preferences& prefs_add() {
  static Preferences prefs;
  return prefs;
}

Preferences& prefs_state() {
  static Preferences prefs;
  return prefs;
}

Preferences& prefs_windows() {
  static Preferences prefs;
  return prefs;
}

Preferences& prefs_recent() {
  static Preferences prefs;
  return prefs;
}

Preferences& prefs_lang() {
  static Preferences prefs;
  return prefs;
}

Preferences& prefs_misc() {
  static Preferences prefs;
  return prefs;
}

Preferences& prefs_recent_archives() {
  static Preferences prefs;
  return prefs;
}

Preferences& prefs_recent_extract() {
  static Preferences prefs;
  return prefs;
}

Preferences& prefs_interface() {
  static Preferences prefs;
  return prefs;
}

Preferences& prefs_recent_splitfiles() {
  static Preferences prefs;
  return prefs;
}

Preferences& prefs_recent_splitdirs() {
  static Preferences prefs;
  return prefs;
}

Preferences::Preferences(const char* dir, const char* file) { init(dir, file); }

Preferences::Preferences() = default;

Preferences::~Preferences() {
  // Write settings to the file before dying
  write_prefs();
}

void Preferences::init(const char* dir, const char* file) {
  BString location_str = dir;
  location_str << '/' << file;
  location_str.ReplaceAll("//", "/");  // BugFix: In case of invalid paths
  set_location(location_str.String());
  read_prefs();
}

void Preferences::set_location(const char* path) { prefs_path_str_ = path; }

const char* Preferences::location() const {
  return prefs_path_str_.Length() > 0 ? prefs_path_str_.String() : nullptr;
}

void Preferences::close() {
  write_prefs();
  prefs_path_str_ = "";
}

void Preferences::write_prefs() {
  // Serialize contents of "prefs" to a file on disk
  if (prefs_path_str_.Length() > 0 && !is_empty()) {
    // Create settings directory if need be
    const BPath file_path(prefs_path_str_.String());
    BPath settings_dir_path;
    file_path.GetParent(&settings_dir_path);
    const BEntry settings_dir_entry(settings_dir_path.Path(), true);
    if (!settings_dir_entry.Exists()) {
      create_directory(settings_dir_path.Path(), 0777);
    }

    // NewGUI port: NewGUI's Message flattens into bytes (its own format, not
    // Haiku's)
    auto flattened = flatten();
    if (!flattened) {
      return;
    }
    BFile file(prefs_path_str_.String(),
               B_CREATE_FILE | B_ERASE_FILE | B_WRITE_ONLY);
    if (file.InitCheck() == B_OK) {
      file.Write(flattened->data(), flattened->size());
    }
  }
}

void Preferences::read_prefs() {
  // Load "prefs" from the preferences file
  if (prefs_path_str_.Length() == 0) {
    return;
  }

  BFile file(prefs_path_str_.String(), B_READ_ONLY);
  off_t size = 0;
  if (file.InitCheck() != B_OK || file.GetSize(&size) != B_OK || size <= 0 ||
      size > 16L * 1024L * 1024L) {
    return;
  }

  std::vector<std::byte> data((size_t)size);
  if (std::cmp_equal(file.Read(data.data(), data.size()), data.size())) {
    (void)unflatten(data);
  }
}

void Preferences::set_color(const char* name, const gfx::Color& color) {
  auto component = [](float value) -> uint32 {
    return (uint32)std::lround(std::fmin(std::fmax(value, 0.0F), 1.0F) *
                               255.0F);
  };
  (void)set_int32(
      name, (int32)((component(color.r) << 24) | (component(color.g) << 16) |
                    (component(color.b) << 8) | component(color.a)));
}

bool Preferences::find_bool_def(const char* name, bool default_value) const {
  return get_bool(name, default_value);
}

int8 Preferences::find_int8_def(const char* name, int8 default_value) const {
  return get_int8(name, default_value);
}

int16 Preferences::find_int16_def(const char* name, int16 default_value) const {
  return get_int16(name, default_value);
}

gfx::Color Preferences::find_color_def(const char* name,
                                       const gfx::Color& default_value) const {
  auto value = find_int32(name);
  if (!value) {
    return default_value;
  }

  const auto val = (uint32)*value;
  return gfx::Color::from_rgba8((uint8)(val >> 24), (uint8)(val >> 16),
                                (uint8)(val >> 8), (uint8)val);
}

namespace {

BString& cached_settings_directory() {
  static BString directory;
  return directory;
}

}  // namespace

void set_settings_directory(const char* path) {
  cached_settings_directory() = path != nullptr ? path : "";
}

const char* settings_directory() {
  return cached_settings_directory().String();
}

}  // namespace beezer_app

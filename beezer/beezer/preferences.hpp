/*
 * Copyright (c) 2011, Ramshankar (aka Teknomancer)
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
#include <libbeezer/newgui.hpp>
#include <libngui/gfx/color.hpp>
#include <libngui/message.hpp>

namespace beezer_app {

// NewGUI port: NewGUI's Message has set_bool(), set_rect() ... (add or replace)
// and get_bool(name, default) ... itself, which Haiku's lacked and this class
// added; the ones left here are the reading with a default under Beezer's names
// and the colors, which are kept as one int32 (0xRRGGBBAA) as before.

class Preferences : public Message {
 public:
  Preferences();
  Preferences(const char* dir, const char* file);
  ~Preferences();
  Preferences(const Preferences&) = delete;
  Preferences& operator=(const Preferences&) = delete;
  Preferences(Preferences&&) = delete;
  Preferences& operator=(Preferences&&) = delete;

  // Additional hooks
  void init(const char* dir, const char* file);
  void write_prefs();
  void read_prefs();
  void set_location(const char* path);
  [[nodiscard]] const char* location() const;
  // Beezer: writes the settings and lets go of the file, so that the destructor
  // writes nothing; for the global ones (_prefs_...), whose destructors run
  // after main(), when the storage kit's own statics may be gone
  // (Beezer::~Beezer())
  void close();

  void set_color(const char* name, const gfx::Color& color);

  bool find_bool_def(const char* name, bool default_value) const;
  int8 find_int8_def(const char* name, int8 default_value) const;
  int16 find_int16_def(const char* name, int16 default_value) const;
  gfx::Color find_color_def(const char* name,
                            const gfx::Color& default_value) const;

 private:
  // Private members
  BString prefs_path_str_;
};

// Beezer's settings, one file each; Beezer::init_prefs() names the files.
// NewGUI port: functions, whose objects come into being on first use (Haiku's
// version had global objects)
Preferences& prefs_colors();
Preferences& prefs_paths();
Preferences& prefs_extract();
Preferences& prefs_add();
Preferences& prefs_state();
Preferences& prefs_windows();
Preferences& prefs_recent();
Preferences& prefs_lang();
Preferences& prefs_misc();
Preferences& prefs_recent_archives();
Preferences& prefs_recent_extract();
Preferences& prefs_interface();
Preferences& prefs_recent_splitfiles();
Preferences& prefs_recent_splitdirs();

// The folder of Beezer's settings (NewGUI port: Haiku's version kept it in the
// application object, _bzr()->m_settingsPathStr); empty until the application
// sets it
void set_settings_directory(const char* path);
const char* settings_directory();

}  // namespace beezer_app

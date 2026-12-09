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

#include <chrono>

namespace beezer_app {

constexpr const char* app_title = "Beezer";

constexpr const char* rule_file_name = "_bzr_rules.txt";
constexpr const char* doc_dir_name = "docs/";
constexpr const char* settings_dir_name = "Beezer";

constexpr const char* settings_mainwindow = "mainwindow_settings";
constexpr const char* settings_colors = "colors_settings";
constexpr const char* settings_paths = "paths_settings";
constexpr const char* settings_extract = "extract_settings";
constexpr const char* settings_add = "add_settings";
constexpr const char* settings_state = "state_settings";
constexpr const char* settings_windows = "windows_settings";
constexpr const char* settings_recent = "recent_settings";
constexpr const char* settings_lang = "lang_settings";
constexpr const char* settings_misc = "misc_settings";
constexpr const char* settings_recent_archives = "recent_archives";
constexpr const char* settings_recent_extract = "recent_extracts";
constexpr const char* settings_interface = "interface_settings";
constexpr const char* settings_recent_split_files = "recent_split_files";
constexpr const char* settings_recent_split_dirs = "recent_split_folders";

constexpr const char* ui_attribute = "bzr:ui";
constexpr const char* ark_attribute = "bzr:ark";

// NewGUI port: the version is the project's (CMakeLists.txt, BEEZER_VERSION),
// so that the about window, the release tag and vcpkg.json cannot disagree; the
// architecture by today's compilers (Haiku's version wrote "0.99" here and knew
// __INTEL__, taking anything else for PowerPC)
#ifndef BEEZER_VERSION
#error "BEEZER_VERSION comes from CMake (beezer/CMakeLists.txt)"
#endif
#if defined(__x86_64__)
#define K_APP_VERSION BEEZER_VERSION " (x86_64)"
#elif defined(__aarch64__)
#define K_APP_VERSION BEEZER_VERSION " (arm64)"
#elif defined(__i386__) || defined(__INTEL__)
#define K_APP_VERSION BEEZER_VERSION " (x86)"
#else
#define K_APP_VERSION BEEZER_VERSION
#endif

constexpr std::chrono::microseconds barber_pole_pulse_rate{100000};

}  // namespace beezer_app

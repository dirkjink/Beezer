/*
 * Copyright (c) 2011, Ramshankar (aka Teknomancer)
 * Copyright (c) 2011, Chris Roberts
 * All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without modification,
 * are permitted provided that the following conditions are met:
 *
 * -> Redistributions of source code must retain the above copyright notice, this
 *    list of conditions and the following disclaimer.
 * -> Redistributions in binary form must reproduce the above copyright notice,
 *    this list of conditions and the following disclaimer in the documentation
 *    and/or other materials provided with the distribution.
 * -> Neither the name of the author nor the names of its contributors may
 *    be used to endorse or promote products derived from this software without
 *    specific prior written permission.
 *
 * THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS" AND
 * ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED
 * WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE
 * DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDER OR CONTRIBUTORS BE LIABLE
 * FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL
 * DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR
 * SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER
 * CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY,
 * OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
 * OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */

#ifndef _PREFERENCES_H
#define _PREFERENCES_H

#include <String.h>

#include <libngui/Message.hpp>
#include <libngui/gfx/Color.hpp>

#include <libbeezer/NewGUI.hpp>

// NewGUI port: NewGUI's BMessage has SetBool(), SetRect() ... (add or replace) and
// GetBool(name, default) ... itself, which Haiku's lacked and this class added; the ones left
// here are the reading with a default under Beezer's names and the colors, which are kept as
// one int32 (0xRRGGBBAA) as before.

class Preferences : public BMessage
{
    public:
        Preferences();
        Preferences(const char* dir, const char* file);
        ~Preferences();

        // Additional hooks
        virtual void        Init(const char* dir, const char* file);
        virtual void        WritePrefs();
        virtual void        ReadPrefs();
        virtual void        SetLocation(const char* path);
        const char*         Location() const;
        // Beezer: writes the settings and lets go of the file, so that the destructor writes
        // nothing; for the global ones (_prefs_...), whose destructors run after main(), when the
        // storage kit's own statics may be gone (Beezer::~Beezer())
        void                Close();

        void                SetColor(const char* name, const gfx::Color& color);

        bool                FindBoolDef(const char* name, bool defaultValue) const;
        int8                FindInt8Def(const char* name, int8 defaultValue) const;
        int16               FindInt16Def(const char* name, int16 defaultValue) const;
        gfx::Color          FindColorDef(const char* name, const gfx::Color& defaultValue) const;

    private:
        // Private members
        BString             m_prefsPathStr;
};

extern Preferences _prefs_colors;
extern Preferences _prefs_paths;
extern Preferences _prefs_extract;
extern Preferences _prefs_add;
extern Preferences _prefs_state;
extern Preferences _prefs_windows;
extern Preferences _prefs_recent;
extern Preferences _prefs_lang;
extern Preferences _prefs_misc;
extern Preferences _prefs_recent_archives;
extern Preferences _prefs_recent_extract;
extern Preferences _prefs_interface;
extern Preferences _prefs_recent_splitfiles;
extern Preferences _prefs_recent_splitdirs;

// The folder of Beezer's settings (NewGUI port: Haiku's version kept it in the application object,
// _bzr()->m_settingsPathStr); empty until the application sets it
void SetSettingsDirectory(const char* path);
const char* SettingsDirectory();

#endif /* _PREFERENCES_H */

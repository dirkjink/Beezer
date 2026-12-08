/*
 * Copyright (c) 2009, Ramshankar (aka Teknomancer)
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

#include <Directory.h>
#include <Entry.h>
#include <File.h>
#include <Path.h>
#include <String.h>

#include <cmath>
#include <vector>

#include <beezer/Preferences.hpp>


Preferences _prefs_colors,
            _prefs_paths,
            _prefs_extract,
            _prefs_add,
            _prefs_state,
            _prefs_windows,
            _prefs_recent,
            _prefs_lang,
            _prefs_misc,
            _prefs_recent_archives,
            _prefs_recent_extract,
            _prefs_interface,
            _prefs_recent_splitfiles,
            _prefs_recent_splitdirs;



Preferences::Preferences(const char* dir, const char* file)
{
    Init(dir, file);
}



Preferences::Preferences()
{
}



Preferences::~Preferences()
{
    // Write settings to the file before dying
    WritePrefs();
}



void Preferences::Init(const char* dir, const char* file)
{
    BString locationStr = dir;
    locationStr << '/' << file;
    locationStr.ReplaceAll("//", "/");         // BugFix: In case of invalid paths
    SetLocation(locationStr.String());
    ReadPrefs();
}



void Preferences::SetLocation(const char* path)
{
    m_prefsPathStr = path;
}



const char* Preferences::Location() const
{
    return m_prefsPathStr.Length() > 0 ? m_prefsPathStr.String() : NULL;
}



void Preferences::Close()
{
    WritePrefs();
    m_prefsPathStr = "";
}



void Preferences::WritePrefs()
{
    // Serialize contents of "prefs" to a file on disk
    if (m_prefsPathStr.Length() > 0 && IsEmpty() == false)
    {
        // Create settings directory if need be
        BPath filePath(m_prefsPathStr.String());
        BPath settingsDirPath;
        filePath.GetParent(&settingsDirPath);
        BEntry settingsDirEntry(settingsDirPath.Path(), true);
        if (settingsDirEntry.Exists() == false)
            create_directory(settingsDirPath.Path(), 0777);

        // NewGUI port: NewGUI's BMessage flattens into bytes (its own format, not Haiku's)
        auto flattened = Flatten();
        if (!flattened)
            return;
        BFile file(m_prefsPathStr.String(), B_CREATE_FILE | B_ERASE_FILE | B_WRITE_ONLY);
        if (file.InitCheck() == B_OK)
            file.Write(flattened->data(), flattened->size());
    }
}



void Preferences::ReadPrefs()
{
    // Load "prefs" from the preferences file
    if (m_prefsPathStr.Length() == 0)
        return;

    BFile file(m_prefsPathStr.String(), B_READ_ONLY);
    off_t size = 0;
    if (file.InitCheck() != B_OK || file.GetSize(&size) != B_OK || size <= 0 || size > 16L * 1024L * 1024L)
        return;

    std::vector<std::byte> data((size_t)size);
    if (file.Read(data.data(), data.size()) == (ssize_t)data.size())
        (void)Unflatten(data);
}



void Preferences::SetColor(const char* name, const gfx::Color& color)
{
    auto component = [](float value) -> uint32
    {
        return (uint32)std::lround(std::fmin(std::fmax(value, 0.0f), 1.0f) * 255.0f);
    };
    (void)SetInt32(name, (int32)((component(color.r) << 24) | (component(color.g) << 16)
                                 | (component(color.b) << 8) | component(color.a)));
}



bool Preferences::FindBoolDef(const char* name, bool defaultValue) const
{
    return GetBool(name, defaultValue);
}



int8 Preferences::FindInt8Def(const char* name, int8 defaultValue) const
{
    return GetInt8(name, defaultValue);
}



int16 Preferences::FindInt16Def(const char* name, int16 defaultValue) const
{
    return GetInt16(name, defaultValue);
}



gfx::Color Preferences::FindColorDef(const char* name, const gfx::Color& defaultValue) const
{
    auto value = FindInt32(name);
    if (!value)
        return defaultValue;

    const uint32 val = (uint32)*value;
    return gfx::Color::FromRgba8((uint8)(val >> 24), (uint8)(val >> 16), (uint8)(val >> 8),
                                 (uint8)val);
}



static BString sSettingsDirectory;



void SetSettingsDirectory(const char* path)
{
    sSettingsDirectory = path != NULL ? path : "";
}



const char* SettingsDirectory()
{
    return sSettingsDirectory.String();
}

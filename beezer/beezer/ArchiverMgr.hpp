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

#ifndef _ARCHIVER_MGR_H
#define _ARCHIVER_MGR_H

#include <List.h>
#include <SupportDefs.h>

#include <libngui/Messenger.hpp>

#include <memory>
#include <string>
#include <utility>
#include <vector>

#include <libbeezer/Archivers.hpp>
#include <libbeezer/NewGUI.hpp>

class Archiver;

// NewGUI port: the archivers are part of Beezer (Archivers.h); what is left
// here is for the windows: the menu of archive types and making an archiver
// with the user told of missing programs.
std::unique_ptr<BPopUpMenu> BuildArchiveTypesMenu(const BMessenger& target,
                                                  BList* extensionStrings);
Archiver* NewArchiver(const char* name, bool popupErrors, status_t* returnCode);
void ShowArchiverErrors(status_t result);

// An item of the archiver's settings menu that was chosen
// (BZR_MENUITEM_SELECTED, \a message): a check item is toggled, if it is still
// one of that menu (radio items mark themselves)
void ToggleArchiverMenuItem(const Archiver* archiver, const BMessage* message);

// NewGUI port: the save dialog of the system takes no menu of archive types
// (Haiku's panel had one), so the name tells the type: the archive types with
// their extensions (for the dialog's filters), and the type of a new archive
// named \a name; a name without a known extension gets that of the default type
// (kPfDefaultArk, else the last type, as Haiku's panel chose it).
std::vector<std::pair<std::string, std::string>> ArchiveTypesAndExtensions();
std::string ArchiveTypeForNewName(std::string& name);

#endif /* _ARCHIVER_MGR_H */

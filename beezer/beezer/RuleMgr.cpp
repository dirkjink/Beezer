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

#include <Debug.h>
#include <File.h>
#include <List.h>
#include <NodeInfo.h>
#include <Path.h>
#include <String.h>

#include <libngui/MimeType.hpp>

#include <fstream>

#include <libbeezer/NewGUI.hpp>
#include <beezer/RuleDefaults.hpp>
#include <beezer/RuleMgr.hpp>



MimeRule::MimeRule(const char* mime, const char* extension)
{
    m_mime = mime;
    m_extension = extension;
}





int32 RuleMgr::m_runCount = 0;

RuleMgr::RuleMgr(BDirectory* ruleDir, const char* ruleFile)
{
    // You only need one instance per application
    if (atomic_add(&m_runCount, 1) != 0)
        debugger("only one RuleMgr instance allowed/necessary");
    m_ruleList = new BList(10L);

    BEntry rulesEntry(ruleDir, ruleFile);
    // If we can't find our rules file then create a default one
    if (!rulesEntry.Exists())
    {
        BFile defaultRulesFile(&rulesEntry, B_WRITE_ONLY | B_CREATE_FILE);
        if (defaultRulesFile.InitCheck() != B_OK)
            return;

        defaultRulesFile.Write(kDefaultRules, strlen(kDefaultRules));
        defaultRulesFile.Unset();
    }

    ReadRules(&rulesEntry);
}



RuleMgr::~RuleMgr()
{
    for (int32 i = 0; i < m_ruleList->CountItems(); i++)
        delete (MimeRule*)m_ruleList->ItemAtFast(i);
    delete m_ruleList;
    atomic_add(&m_runCount, -1);
}



void RuleMgr::ReadRules(BEntry* rulesEntry)
{
    const int32 len = B_MIME_TYPE_LENGTH+30;    // we don't care for extensions more than 30 characters long ;-P
    char buffer[len];
    BPath rulePath(rulesEntry);

    std::fstream f(rulePath.Path(), std::ios::in);
    if (!f)
        return;

    while (!f.eof())
    {
        f.getline(buffer, len, '\n');

        // skip comments and blank lines
        if (buffer[0] == '#' || buffer[0] == '\0')
            continue;

        BString tempBuf = buffer;
        BString mime, extension;
        int32 equalIndex = tempBuf.FindFirst('=');
        int32 lineLen = tempBuf.Length();

        if (equalIndex > 0 && equalIndex < lineLen)
        {
            // abcd=defg           assume "abcd" is mimetype and "defg" is extension
            // 012345678
            // Segregate mime type into mime and extension strings
            tempBuf.CopyInto(mime, 0L, equalIndex);
            tempBuf.CopyInto(extension, equalIndex + 1, lineLen - equalIndex);
            m_ruleList->AddItem(new MimeRule(mime.String(), extension.String()));
        }
    }

    f.close();
}



char* RuleMgr::ValidateFileType(BPath* filePath) const
{
    // NewGUI port: Haiku's version compared the file's type attribute with the rules, corrected a
    // wrong one with update_mime_info() and returned NULL when the attribute was right (the caller
    // then read it). On Linux files rarely have a type attribute and there is no MIME database to
    // ask; so the type comes from, in this order: the first rule (in the order of the rules file,
    // as before) whose extension the name ends with, the type attribute if it is a
    // type one of the rules knows, the type NewGUI guesses from the name. The type is always
    // returned (new[]ed, the caller deletes it), NULL only if none is found.
    BString fileName = filePath->Leaf();
    for (int32 i = 0; i < m_ruleList->CountItems(); i++)
    {
        MimeRule* rule = (MimeRule*)m_ruleList->ItemAtFast(i);
        int32 foundIndex = fileName.IFindLast(rule->m_extension.String());

        // xyz.zip           .zip
        // 0123457           0123
        //    (len7)           (len4)
        // Check if extension matches
        if (foundIndex > 0 && foundIndex == fileName.Length() - rule->m_extension.Length())
        {
            char* mime = new char[rule->m_mime.Length() + 1];
            strcpy(mime, rule->m_mime.String());
            return mime;
        }
    }

    // Like say a .zip named "test" without any extension but with correct mime
    char type[B_MIME_TYPE_LENGTH + 1];
    BNode node(filePath->Path());
    BNodeInfo nodeInfo(&node);
    if (nodeInfo.GetType(type) == B_OK)
    {
        for (int32 i = 0; i < m_ruleList->CountItems(); i++)
        {
            MimeRule* rule = (MimeRule*)m_ruleList->ItemAtFast(i);
            if (strcmp(rule->m_mime.String(), type) == 0)
            {
                char* mime = new char[B_MIME_TYPE_LENGTH + 1];
                strcpy(mime, type);
                return mime;
            }
        }
    }

    const BMimeType guessed = BMimeType::GuessMimeType(fileName.String());
    if (guessed.IsValid())
    {
        const std::string& guessedType = guessed.Type();
        char* mime = new char[guessedType.size() + 1];
        strcpy(mime, guessedType.c_str());
        return mime;
    }

    // If no mime-type or extension matched, return NULL
    return NULL;
}

/*
 * Copyright 2026, Beezer contributors.
 * Distributed under the terms of the MIT License.
 */

#include <libbeezer/Archivers.hpp>

#include <stdlib.h>
#include <string.h>

#include <memory>

#include <libbeezer/Archiver.hpp>


// The factories, one in each archiver's source; the archivers' headers define the names of
// their programs as macros, which differ from header to header
Archiver* Newz7Archiver();
Archiver* NewBZipArchiver();
Archiver* NewGZipArchiver();
Archiver* NewLhaArchiver();
Archiver* NewRarArchiver();
Archiver* NewTarArchiver();
Archiver* NewXzArchiver();
Archiver* NewZipArchiver();


namespace {


typedef Archiver* (*ArchiverFactory)();


// The archivers Haiku's build installed as add-ons (arj stayed disabled there), in the order of
// their names in the add-on directory
const ArchiverFactory kArchivers[] = {
    Newz7Archiver,
    NewBZipArchiver,
    NewGZipArchiver,
    NewLhaArchiver,
    NewRarArchiver,
    NewTarArchiver,
    NewXzArchiver,
    NewZipArchiver
};


} // namespace


Archiver* ArchiverForMime(const char* mimeType)
{
    for (ArchiverFactory factory : kArchivers)
    {
        std::unique_ptr<Archiver> ark(factory());
        BList* mimeList = ark->MimeTypeList();
        for (int32 i = 0; i < mimeList->CountItems(); i++)
        {
            if (strcmp(static_cast<const char*>(mimeList->ItemAt(i)), mimeType) == 0)
                return ark.release();
        }
    }

    return NULL;
}



Archiver* ArchiverForType(const char* archiverType)
{
    for (ArchiverFactory factory : kArchivers)
    {
        std::unique_ptr<Archiver> ark(factory());
        if (strcmp(ark->ArchiveType(), archiverType) == 0)
            return ark.release();
    }

    return NULL;
}



BList ArchiversInstalled(BList* extensionStrings)
{
    // NewGUI port: the archivers that can make archives, as the list is for creating them (Haiku's
    // version offered rar too, which unrar cannot make)
    BList installedArkList;
    for (ArchiverFactory factory : kArchivers)
    {
        std::unique_ptr<Archiver> ark(factory());
        if (ark->CanCreateArchives() == false)
            continue;
        installedArkList.AddItem((void*)strdup(ark->ArchiveType()));
        if (extensionStrings)
            extensionStrings->AddItem((void*)strdup(ark->ArchiveExtension()));
    }

    return installedArkList;
}

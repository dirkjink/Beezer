/*
 * Copyright 2026, Beezer contributors.
 * Distributed under the terms of the MIT License.
 */
#ifndef _ARCHIVERS_H
#define _ARCHIVERS_H

#include <libbeezer/export.hpp>

#include <List.h>

class Archiver;

/*!
        \file
        \brief The archivers Beezer has, linked in (NewGUI port: in place of
        Haiku's add-on directory).
*/

//! A new archiver for the MIME type \a mimeType, which the caller deletes; NULL
//! for an unknown type.
LIBBEEZER_EXPORT Archiver* ArchiverForMime(const char* mimeType);
//! A new archiver of the format \a archiverType ("zip"), which the caller
//! deletes; NULL for an unknown format.
LIBBEEZER_EXPORT Archiver* ArchiverForType(const char* archiverType);
//! The names of all formats (strdup()ed strings the caller frees), and their
//! extensions in
//! \a extensionStrings.
LIBBEEZER_EXPORT BList ArchiversInstalled(BList* extensionStrings);

#endif /* _ARCHIVERS_H */

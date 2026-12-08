/*
 * Copyright 2026, Beezer contributors.
 * Distributed under the terms of the MIT License.
 */
#ifndef _ARCHIVERS_H
#define _ARCHIVERS_H

#include <List.h>

class Archiver;

// NewGUI port: the archivers Beezer has, in place of its add-on directory.
// Each call makes a new archiver, which the caller deletes; NULL for an
// unknown type or MIME type.

Archiver* ArchiverForMime(const char* mimeType);
Archiver* ArchiverForType(const char* archiverType);
// The types of all archivers (strdup()ed strings the caller frees), and
// their extensions in \a extensionStrings
BList ArchiversInstalled(BList* extensionStrings);

#endif /* _ARCHIVERS_H */

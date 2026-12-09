/*
 * Copyright 2026, Beezer contributors.
 * Distributed under the terms of the MIT License.
 */
#pragma once

#include <libbeezer/export.hpp>

#include <List.h>

namespace beezer {

class Archiver;

/*!
        \file
        \brief The archivers Beezer has, linked in (NewGUI port: in place of
        Haiku's add-on directory).
*/

//! A new archiver for the MIME type \a mimeType, which the caller deletes; NULL
//! for an unknown type.
LIBBEEZER_EXPORT Archiver* archiver_for_mime(const char* mime_type);
//! A new archiver of the format \a archiverType ("zip"), which the caller
//! deletes; NULL for an unknown format.
LIBBEEZER_EXPORT Archiver* archiver_for_type(const char* archiver_type);
//! The names of all formats (strdup()ed strings the caller frees), and their
//! extensions in
//! \a extensionStrings.
LIBBEEZER_EXPORT BList archivers_installed(BList* extension_strings);

}  // namespace beezer

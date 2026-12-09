/*
 * Copyright 2026, Beezer contributors.
 * Distributed under the terms of the MIT License.
 */

#pragma once

namespace beezer {

class Archiver;

// The factories, one in each archiver's source (NewGUI port: in place of the
// add-ons' load_archiver()); archivers.cpp lists them. They have a header of
// their own because the archivers' headers define the names of their programs
// as macros, which differ from header to header.
namespace details {

Archiver* new_z7_archiver();
Archiver* new_bzip_archiver();
Archiver* new_gzip_archiver();
Archiver* new_lha_archiver();
Archiver* new_rar_archiver();
Archiver* new_tar_archiver();
Archiver* new_xz_archiver();
Archiver* new_zip_archiver();

}  // namespace details

}  // namespace beezer

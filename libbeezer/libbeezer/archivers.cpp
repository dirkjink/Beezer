/*
 * Copyright 2026, Beezer contributors.
 * Distributed under the terms of the MIT License.
 */

#include <libbeezer/archivers.hpp>

#include <libbeezer/archiver.hpp>

#include <array>
#include <memory>

#include <cstdlib>
#include <cstring>

namespace beezer {

// The factories, one in each archiver's source; the archivers' headers define
// the names of their programs as macros, which differ from header to header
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

namespace {

using ArchiverFactory = Archiver* (*)();

// The archivers Haiku's build installed as add-ons (arj stayed disabled there),
// in the order of their names in the add-on directory
const auto archiver_factories = std::to_array<ArchiverFactory>(
    {details::new_z7_archiver, details::new_bzip_archiver,
     details::new_gzip_archiver, details::new_lha_archiver,
     details::new_rar_archiver, details::new_tar_archiver,
     details::new_xz_archiver, details::new_zip_archiver});

}  // namespace

Archiver* archiver_for_mime(const char* mime_type) {
  for (ArchiverFactory factory : archiver_factories) {
    std::unique_ptr<Archiver> ark(factory());
    BList* mime_list = ark->mime_type_list();
    for (int32 i = 0; i < mime_list->CountItems(); i++) {
      if (strcmp(static_cast<const char*>(mime_list->ItemAt(i)), mime_type) ==
          0) {
        return ark.release();
      }
    }
  }

  return nullptr;
}

Archiver* archiver_for_type(const char* archiver_type) {
  for (ArchiverFactory factory : archiver_factories) {
    std::unique_ptr<Archiver> ark(factory());
    if (strcmp(ark->archive_type(), archiver_type) == 0) {
      return ark.release();
    }
  }

  return nullptr;
}

BList archivers_installed(BList* extension_strings) {
  // NewGUI port: the archivers that can make archives, as the list is for
  // creating them (Haiku's version offered rar too, which unrar cannot make)
  BList installed_ark_list;
  for (ArchiverFactory factory : archiver_factories) {
    std::unique_ptr<Archiver> ark(factory());
    if (!ark->can_create_archives()) {
      continue;
    }
    installed_ark_list.AddItem((void*)strdup(ark->archive_type()));
    if (extension_strings != nullptr) {
      extension_strings->AddItem((void*)strdup(ark->archive_extension()));
    }
  }

  return installed_ark_list;
}

}  // namespace beezer

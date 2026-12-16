/*
 * Copyright 2026, Beezer contributors.
 * Distributed under the terms of the MIT License.
 */

// The archivers with the real programs (zip, unzip, tar ...): create an
// archive, list it, extract it, delete from it and add to it, as Beezer's
// windows do. An archiver whose programs are missing is skipped.

#include <libbeezer/archiver.hpp>

#include <libbeezer/archivers.hpp>
#include <libbeezer/hash_table.hpp>
#include <libbeezer/list_entry.hpp>
#include <libbeezer/private/temp_directory.hpp>
#include <libbeezer/shared.hpp>

#include <Directory.h>
#include <Entry.h>
#include <Errors.h>
#include <Path.h>
#include <String.h>
#include <SupportDefs.h>
#include <gtest/gtest.h>
#include <libngui/app_defs.hpp>
#include <libngui/looper.hpp>
#include <libngui/message.hpp>
#include <libngui/messenger.hpp>
#include <libngui/widgets/menu.hpp>
#include <libngui/widgets/menu_item.hpp>

#include <array>
#include <cstdlib>
#include <ctime>
#include <fstream>
#include <ios>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <ostream>
#include <set>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include <stdlib.h>  // NOLINT(modernize-deprecated-headers): POSIX's setenv(), unsetenv()
#include <sys/time.h>
#include <time.h>  // NOLINT(modernize-deprecated-headers): POSIX's tzset()

namespace beezer {

namespace {

using namespace std::chrono_literals;

struct ArchiverCase {
  const char* type;
  const char* extension;
  bool can_test;
  bool can_delete;
  // how exactly the listing shows a date: lha shows the day only for files
  // older than half a year (as ls does)
  double date_precision = 60;
};

std::ostream& operator<<(std::ostream& out, const ArchiverCase& archiver) {
  return out << archiver.type;
}

// The files every archive starts with, by their paths in the archive
const std::map<std::string, std::string> test_files = {
    {"a.txt", "alpha\n"},
    {"dir/b.c", "int b;\n"},
    {"dir/sub/c.png", std::string("\x89PNG\r\n\x1a\n\0binary\0", 16)},
};

void write_file(const std::string& path, const std::string& content) {
  std::ofstream out(path, std::ios::binary);
  out << content;
}

std::string read_file(const std::string& path) {
  const std::ifstream in(path, std::ios::binary);
  std::stringstream content;
  content << in.rdbuf();
  return content.str();
}

// Receives the archivers' progress messages, as Beezer's progress window.
class ProgressLooper : public Looper {
 public:
  explicit ProgressLooper(std::shared_ptr<std::vector<std::string>> texts)
      : Looper("progress"), texts_(std::move(texts)) {}

  void message_received(Message* message) override {
    if (message->what == bzr_update_progress) {
      static std::mutex lock;
      const std::lock_guard<std::mutex> locker(lock);
      texts_->emplace_back(message->get_string("text", ""));
      (void)message->send_reply(Message('DUMB'));
      return;
    }
    Looper::message_received(message);
  }

 private:
  std::shared_ptr<std::vector<std::string>> texts_;
};

class ArchiverTest : public testing::TestWithParam<ArchiverCase> {
 protected:
  void SetUp() override {
    // A time zone with daylight saving time, so that the dates in summer test
    // the conversion of each program's listing (7-Zip 23 converts with today's
    // offset), also where the tests run in UTC
    if (const char* time_zone = getenv("TZ")) {
      time_zone_ = time_zone;
    }
    setenv("TZ", "Europe/Berlin", 1);
    tzset();

    archiver_.reset(archiver_for_type(GetParam().type));
    ASSERT_NE(archiver_, nullptr);
    if (archiver_->init_check() == bzr_binary_missing) {
      GTEST_SKIP() << "the programs for " << GetParam().type << " are missing";
    }

    archiver_->set_settings_directory_path(temp_.child("settings").c_str());
    archiver_->load_settings_menu();
    archiver_->set_temp_directory_path(temp_.path().c_str());

    ASSERT_EQ(create_directory(temp_.child("source/dir/sub").c_str(), 0755),
              B_OK);
    for (const auto& [path, content] : test_files) {
      write_file(temp_.child("source/" + path), content);
    }
    // a known date for the listings, in local time as the programs list it; in
    // summer, so that daylight saving time counts where there is one
    struct tm date = {};
    date.tm_year = 2023 - 1900;
    date.tm_mon = 6;
    date.tm_mday = 12;
    date.tm_hour = 8;
    date.tm_min = 32;
    date.tm_isdst = -1;
    date_ = mktime(&date);
    for (const auto& [path, content] : test_files) {
      // <sys/time.h> provides timeval, which glibc declares in an internal
      // header
      // NOLINTNEXTLINE(misc-include-cleaner)
      const auto times = std::to_array<timeval>(
          {{.tv_sec = date_, .tv_usec = 0}, {.tv_sec = date_, .tv_usec = 0}});
      ASSERT_EQ(utimes(temp_.child("source/" + path).c_str(), times.data()), 0);
    }
    archive_path_ = temp_.child(std::string("archive") + GetParam().extension);
  }

  // Creates the archive of the source directory's "a.txt" and "dir". An
  // archiver that cannot make archives (lha with lhasa) gets the ready-made one
  // of libbeezer/tests/data, with the same files and dates, and the test is
  // skipped without one.
  void create(Messenger* progress = nullptr) {
    if (!archiver_->can_create_archives()) {
      const std::string ready =
          std::string(BEEZER_TEST_DATA_DIR) + "/archive" + GetParam().extension;
      if (!BEntry(ready.c_str()).Exists()) {
        GTEST_SKIP() << GetParam().type << " cannot make archives here";
      }
      std::ofstream(archive_path_, std::ios::binary) << read_file(ready);
      return;
    }

    Message files;
    (void)files.add_string(path_field, "a.txt");
    (void)files.add_string(path_field, "dir");
    Message added;
    BPath archive_path(archive_path_.c_str());
    ASSERT_EQ(archiver_->create(&archive_path, temp_.child("source").c_str(),
                                &files, &added, progress, nullptr),
              bzr_done);
    EXPECT_TRUE(BEntry(archive_path_.c_str()).Exists());
    EXPECT_GE(added.get_info(path_field).value_or(FieldInfo{}).count, 3)
        << "the paths the program reported as added";
  }

  // Opens the archive and returns the paths of its files, and of its
  // folders in \a folders.
  std::set<std::string> list(std::set<std::string>* folders = nullptr,
                             std::map<std::string, time_t>* dates = nullptr) {
    std::unique_ptr<Archiver> archiver(archiver_for_type(GetParam().type));
    archiver->load_settings_menu();
    archiver->set_temp_directory_path(temp_.child("list").c_str());
    (void)create_directory(temp_.child("list").c_str(), 0755);
    entry_ref ref;
    EXPECT_EQ(get_ref_for_path(archive_path_.c_str(), &ref), B_OK);
    EXPECT_EQ(archiver->open(&ref), bzr_done);
    BList file_list;
    BList folder_list;
    archiver->fill_lists(&file_list, &folder_list);

    std::set<std::string> files;
    BList* all_files = nullptr;
    BList* all_folders = nullptr;
    archiver->get_lists(all_files, all_folders);
    for (int32 i = 0; i < all_files->CountItems(); i++) {
      auto* entry = static_cast<HashEntry*>(all_files->ItemAt(i));
      ListEntry* row = hash_entry_row(entry);
      EXPECT_NE(row, nullptr);
      if (row != nullptr) {
        files.insert(row->full_path.String());
        if (dates != nullptr) {
          (*dates)[row->full_path.String()] = row->time_value;
        }
        EXPECT_FALSE(row->is_super_item());
        delete row;
      }
    }
    for (int32 i = 0; i < all_folders->CountItems(); i++) {
      auto* entry = static_cast<HashEntry*>(all_folders->ItemAt(i));
      ListEntry* row = hash_entry_row(entry);
      if (row != nullptr) {
        if (folders != nullptr) {
          folders->insert(row->full_path.String());
        }
        EXPECT_TRUE(row->is_super_item());
        delete row;
      }
    }
    return files;
  }

  void TearDown() override {
    if (time_zone_.has_value()) {
      setenv("TZ", time_zone_->c_str(), 1);
    } else {
      unsetenv("TZ");
    }
    tzset();
  }

  static ListEntry* hash_entry_row(HashEntry* entry);

  details::TempDirectory temp_;
  std::unique_ptr<Archiver> archiver_;
  std::string archive_path_;
  time_t date_ = 0;
  std::optional<std::string> time_zone_;
};

}  // namespace

ListEntry* ArchiverTest::hash_entry_row(HashEntry* entry) {
  return entry->clv_item;
}

namespace {

TEST_P(ArchiverTest, CreatesListsAndExtracts) {
  // What is tested: Each archiver (zip, tar, gzip, bzip2, xz, 7zip, lha) with
  // the system's
  //   archive programs, skipped where they are missing: create() of an archive
  //   of three files (one binary) in two folders (lha with lhasa, which cannot
  //   create, reads the ready-made libbeezer/tests/data/archive.lzh), listing
  //   it with open() and fill_lists(), and extract() of all of it, in a time
  //   zone with daylight saving time.
  // Success criteria: Creating reports bzr_done and at least three added paths;
  // the listing holds
  //   exactly the three files and the folders "dir" and "dir/sub"; each file
  //   has the date that was set (within 60 s in local time, daylight saving
  //   time included; lha to the day, as it lists old files); the extracted
  //   files equal the originals byte for byte.
  // Why it matters: This is Beezer's core path, and it parses the text output
  // of the Linux
  //   programs, which differ from Haiku's; a changed output format would show a
  //   wrong or empty list or lose data while extracting.
  create();
  if (IsSkipped()) {
    return;
  }

  std::set<std::string> folders;
  std::map<std::string, time_t> dates;
  EXPECT_EQ(list(&folders, &dates),
            (std::set<std::string>{"a.txt", "dir/b.c", "dir/sub/c.png"}));
  EXPECT_EQ(folders, (std::set<std::string>{"dir", "dir/sub"}));
  // the files' dates as the program lists them (to the minute at least)
  for (const auto& [path, date] : dates) {
    EXPECT_NEAR((double)date, (double)date_, GetParam().date_precision) << path;
  }

  ASSERT_EQ(create_directory(temp_.child("out").c_str(), 0755), B_OK);
  entry_ref archive_ref;
  entry_ref out_ref;
  ASSERT_EQ(get_ref_for_path(archive_path_.c_str(), &archive_ref), B_OK);
  ASSERT_EQ(get_ref_for_path(temp_.child("out").c_str(), &out_ref), B_OK);
  ASSERT_EQ(archiver_->open(&archive_ref), bzr_done);
  EXPECT_EQ(archiver_->extract(&out_ref, nullptr, nullptr, nullptr), bzr_done);
  for (const auto& [path, content] : test_files) {
    EXPECT_EQ(read_file(temp_.child("out/" + path)), content) << path;
  }
}

TEST_P(ArchiverTest, ExtractsWithEverySetting) {
  // What is tested: extract() after every item of the archiver's settings menu
  // that is not in a
  //   radio menu has been flipped, submenus included.
  // Success criteria: Opening and extracting still report bzr_done and a.txt
  // has its content. Why it matters: The settings become options of the archive
  // programs; an option Haiku's
  //   program had and the Linux one has not (unzip, for one) would make every
  //   extraction with that setting fail.
  widgets::Menu* menu = archiver_->settings_menu();
  if (menu == nullptr) {
    GTEST_SKIP() << GetParam().type << " has no settings";
  }
  create();
  if (IsSkipped()) {
    return;
  }

  // every item that is not in a radio menu turned the other way (Haiku's unzip
  // had options Linux' has not)
  std::vector<widgets::Menu*> menus = {menu};
  while (!menus.empty()) {
    widgets::Menu* current = menus.back();
    menus.pop_back();
    for (int32 i = 0; i < current->count_items(); i++) {
      widgets::MenuItem* item = current->item_at(i);
      if (item->submenu() != nullptr) {
        menus.push_back(item->submenu());
      } else if (!current->is_radio_mode()) {
        item->set_marked(!item->is_marked());
      }
    }
  }

  ASSERT_EQ(create_directory(temp_.child("out").c_str(), 0755), B_OK);
  entry_ref archive_ref;
  entry_ref out_ref;
  ASSERT_EQ(get_ref_for_path(archive_path_.c_str(), &archive_ref), B_OK);
  ASSERT_EQ(get_ref_for_path(temp_.child("out").c_str(), &out_ref), B_OK);
  ASSERT_EQ(archiver_->open(&archive_ref), bzr_done);
  EXPECT_EQ(archiver_->extract(&out_ref, nullptr, nullptr, nullptr), bzr_done);
  EXPECT_EQ(read_file(temp_.child("out/a.txt")), "alpha\n");
}

TEST_P(ArchiverTest, ExtractsManyFilesWithoutProgress) {
  // What is tested: create() and extract() of an archive of 1500 files with
  // long names, without a
  //   progress messenger, for the archivers that can make archives.
  // Success criteria: Both report bzr_done and the last file is extracted with
  // its content. Why it matters: The programs print a line per file, more than
  // a pipe holds; if Beezer did not
  //   read their output while nobody watches the progress, the program would
  //   block on the full pipe and the operation would hang.
  if (!archiver_->can_create_archives()) {
    GTEST_SKIP() << GetParam().type << " cannot make archives here";
  }

  // more output than a pipe holds: the programs print a line per file
  ASSERT_EQ(create_directory(temp_.child("many/files").c_str(), 0755), B_OK);
  for (int i = 0; i < 1500; i++) {
    write_file(temp_.child("many/files/a-file-with-a-rather-long-name-" +
                           std::to_string(i)),
               "x");
  }
  Message files;
  Message added;
  (void)files.add_string(path_field, "files");
  BPath archive_path(archive_path_.c_str());
  ASSERT_EQ(archiver_->create(&archive_path, temp_.child("many").c_str(),
                              &files, &added, nullptr, nullptr),
            bzr_done);

  ASSERT_EQ(create_directory(temp_.child("out").c_str(), 0755), B_OK);
  entry_ref archive_ref;
  entry_ref out_ref;
  ASSERT_EQ(get_ref_for_path(archive_path_.c_str(), &archive_ref), B_OK);
  ASSERT_EQ(get_ref_for_path(temp_.child("out").c_str(), &out_ref), B_OK);
  ASSERT_EQ(archiver_->open(&archive_ref), bzr_done);
  EXPECT_EQ(archiver_->extract(&out_ref, nullptr, nullptr, nullptr), bzr_done);
  EXPECT_EQ(
      read_file(temp_.child("out/files/a-file-with-a-rather-long-name-1499")),
      "x");
}

TEST_P(ArchiverTest, ExtractsSelectedFilesWithProgress) {
  // What is tested: extract() of a selection (dir/b.c) with a progress looper
  // that answers the
  //   progress messages as Beezer's progress window does.
  // Success criteria: The extraction reports bzr_done; the progress got exactly
  // one text, "b.c";
  //   dir/b.c is extracted with its content and a.txt is not.
  // Why it matters: Extracting the selected entries is a main window command;
  // extracting more
  //   would overwrite files the user did not ask for, and the progress window
  //   counts on one message per file.
  create();
  if (IsSkipped()) {
    return;
  }

  auto texts = std::make_shared<std::vector<std::string>>();
  Messenger progress = *Looper::run(std::make_unique<ProgressLooper>(texts));

  ASSERT_EQ(create_directory(temp_.child("out").c_str(), 0755), B_OK);
  entry_ref archive_ref;
  entry_ref out_ref;
  ASSERT_EQ(get_ref_for_path(archive_path_.c_str(), &archive_ref), B_OK);
  ASSERT_EQ(get_ref_for_path(temp_.child("out").c_str(), &out_ref), B_OK);
  ASSERT_EQ(archiver_->open(&archive_ref), bzr_done);
  Message selection;
  (void)selection.add_string(path_field, "dir/b.c");
  volatile bool cancel = false;
  EXPECT_EQ(archiver_->extract(&out_ref, &selection, &progress, &cancel),
            bzr_done);

  (void)progress.send_message(msg_quit_requested);
  EXPECT_TRUE(progress.wait_for_looper_quit().has_value());

  EXPECT_EQ(*texts, std::vector<std::string>{"b.c"});
  EXPECT_EQ(read_file(temp_.child("out/dir/b.c")), "int b;\n");
  EXPECT_FALSE(BEntry(temp_.child("out/a.txt").c_str()).Exists());
}

TEST_P(ArchiverTest, DeletesAndAdds) {
  // What is tested: delete_files() of a.txt and Add() of a new file to an
  // existing archive, for the
  //   archivers that can delete and add (lha cannot with lhasa).
  // Success criteria: Both report bzr_done; after deleting, the listing holds
  // only dir/b.c and
  //   dir/sub/c.png; Add() reports "new.txt" as added and the listing then has
  //   it too.
  // Why it matters: Beezer edits archives in place; a wrong delete would remove
  // other entries,
  //   and an add that is not reported would leave the window's list out of step
  //   with the archive.
  if (!GetParam().can_delete || !archiver_->can_delete_files() ||
      !archiver_->can_add_files()) {
    GTEST_SKIP() << GetParam().type << " cannot delete or add here";
  }
  create();
  if (IsSkipped()) {
    return;
  }

  entry_ref archive_ref;
  ASSERT_EQ(get_ref_for_path(archive_path_.c_str(), &archive_ref), B_OK);
  ASSERT_EQ(archiver_->open(&archive_ref), bzr_done);
  Message doomed;
  (void)doomed.add_string(path_field, "a.txt");
  char* output = nullptr;
  EXPECT_EQ(archiver_->delete_files(output, &doomed, nullptr, nullptr),
            bzr_done);
  delete[] output;
  EXPECT_EQ(list(), (std::set<std::string>{"dir/b.c", "dir/sub/c.png"}));

  write_file(temp_.child("source/new.txt"), "new\n");
  Message files;
  (void)files.add_string(path_field, "new.txt");
  Message added;
  EXPECT_EQ(archiver_->add(false, temp_.child("source").c_str(), &files, &added,
                           nullptr, nullptr),
            bzr_done);
  EXPECT_EQ(added.get_string(path_field, ""), "new.txt");
  EXPECT_EQ(list(),
            (std::set<std::string>{"dir/b.c", "dir/sub/c.png", "new.txt"}));
}

TEST_P(ArchiverTest, Tests) {
  // What is tested: test(), the integrity check, of a newly created archive.
  // Success criteria: Archivers that can test report bzr_done (on failure the
  // program's output is
  //   shown); tar, which cannot, reports bzr_not_supported.
  // Why it matters: "Test" tells the user whether an archive is intact; a false
  // failure alarms, a
  //   false success hides damage, and an unsupported test must be reported as
  //   such.
  create();
  if (IsSkipped()) {
    return;
  }
  entry_ref archive_ref;
  ASSERT_EQ(get_ref_for_path(archive_path_.c_str(), &archive_ref), B_OK);
  ASSERT_EQ(archiver_->open(&archive_ref), bzr_done);

  char* output = nullptr;
  const status_t result = archiver_->test(output, nullptr, nullptr);
  if (GetParam().can_test) {
    EXPECT_EQ(result, bzr_done) << (output != nullptr ? output : "");
  } else {
    EXPECT_EQ(result, bzr_not_supported);
  }
  delete[] output;
}

TEST_P(ArchiverTest, KeepsItsSettings) {
  // What is tested: save_settings_menu() and load_settings_menu() in a new
  // archiver, after marking an
  //   unmarked item of a radio menu (the compression levels) and, if there is
  //   one, an unmarked check item.
  // Success criteria: After loading, every changed item is found by its label
  // and is marked, and
  //   the radio menu has exactly one mark.
  // Why it matters: The user's choices for each archive type (compression
  // level, options) must
  //   survive a restart; two marked levels would give the program contradicting
  //   options.
  widgets::Menu* menu = archiver_->settings_menu();
  if (menu == nullptr) {
    GTEST_SKIP() << GetParam().type << " has no settings";
  }

  // an item that is not marked, one of a radio menu (the compression levels)
  // and, if there are any, one that is checked by itself
  widgets::MenuItem* chosen = nullptr;
  widgets::MenuItem* toggled = nullptr;
  std::vector<widgets::Menu*> menus = {menu};
  while (!menus.empty()) {
    widgets::Menu* current = menus.back();
    menus.pop_back();
    for (int32 i = 0; i < current->count_items(); i++) {
      widgets::MenuItem* item = current->item_at(i);
      if (item->submenu() != nullptr) {
        menus.push_back(item->submenu());
      } else if (item->is_marked()) {
        continue;
      } else if (current->is_radio_mode() && chosen == nullptr) {
        chosen = item;
      } else if (!current->is_radio_mode() && toggled == nullptr) {
        toggled = item;
      }
    }
  }
  ASSERT_TRUE(chosen != nullptr || toggled != nullptr);
  std::vector<std::string> labels;
  for (widgets::MenuItem* item : {chosen, toggled}) {
    if (item != nullptr) {
      item->set_marked(true);
      labels.push_back(item->label());
    }
  }
  ASSERT_EQ(create_directory(temp_.child("settings").c_str(), 0755), B_OK);
  archiver_->save_settings_menu();

  std::unique_ptr<Archiver> again(archiver_for_type(GetParam().type));
  again->set_settings_directory_path(temp_.child("settings").c_str());
  again->load_settings_menu();
  ASSERT_NE(again->settings_menu(), nullptr);
  for (const std::string& label : labels) {
    ASSERT_NE(again->settings_menu()->find_item(label), nullptr);
    EXPECT_TRUE(again->settings_menu()->find_item(label)->is_marked()) << label;
  }
  if (chosen != nullptr) {
    // the radio menu has one mark
    widgets::Menu* radio =
        again->settings_menu()->find_item(labels.front())->menu();
    int32 marked = 0;
    for (int32 i = 0; i < radio->count_items(); i++) {
      marked += radio->item_at(i)->is_marked() ? 1 : 0;
    }
    EXPECT_EQ(marked, 1);
  }
}

TEST(ArchiverColumns, HidesTheColumnsAFormatHasNoDataFor) {
  // What is tested: hidden_columns() of zip, tar and gzip.
  // Success criteria: zip hides no column; tar, and gzip with a tar inside (as
  //   it starts), hide the packed size, the ratio, the method and the CRC.
  // Why it matters: Beezer hides these columns of the archive's list; a wrong
  //   field shows an empty column or hides one with data.
  const std::unique_ptr<Archiver> zip(archiver_for_type("zip"));
  const std::unique_ptr<Archiver> tar(archiver_for_type("tar"));
  const std::unique_ptr<Archiver> gzip(archiver_for_type("gzip"));
  ASSERT_NE(zip, nullptr);
  ASSERT_NE(tar, nullptr);
  ASSERT_NE(gzip, nullptr);

  const std::vector<int32> tar_hidden = {field_packed, field_ratio,
                                         field_method, field_crc};
  EXPECT_TRUE(zip->hidden_columns().empty());
  EXPECT_EQ(tar->hidden_columns(), tar_hidden);
  EXPECT_EQ(gzip->hidden_columns(), tar_hidden);
}

INSTANTIATE_TEST_SUITE_P(
    Archivers, ArchiverTest,
    testing::Values(ArchiverCase{"zip", ".zip", true, true},
                    ArchiverCase{"tar", ".tar", false, true},
                    ArchiverCase{"gzip", ".tar.gz", true, true},
                    ArchiverCase{"bzip2", ".tar.bz2", true, true},
                    ArchiverCase{"xz", ".tar.xz", true, true},
                    ArchiverCase{"7zip", ".7z", true, true},
                    ArchiverCase{"lha", ".lzh", true, true, 24 * 60 * 60}),
    [](const testing::TestParamInfo<ArchiverCase>& info) {
      return std::string(info.param.type == std::string("7zip")
                             ? "sevenzip"
                             : info.param.type);
    });

TEST(Archivers, KnowsTheirTypes) {
  // What is tested: archivers_installed() (the types Beezer offers for
  // creating),
  //   archiver_for_mime() and archiver_for_type().
  // Success criteria: zip and tar are offered, rar is not, lha only where its
  // program can make
  //   archives; "application/zip" yields the zip archiver; an unknown MIME type
  //   or type name yields nullptr.
  // Why it matters: Beezer picks the archiver for a file by its MIME type and
  // offers these types
  //   when it creates an archive; a type it cannot create would fail only after
  //   the user chose it, and an unknown type must give no archiver rather than
  //   a wrong one.
  BList extensions;
  const BList types = archivers_installed(&extensions);
  std::set<std::string> names;
  for (int32 i = 0; i < types.CountItems(); i++) {
    names.insert(static_cast<const char*>(types.ItemAt(i)));
    free(types.ItemAt(i));
    free(extensions.ItemAt(i));
  }
  EXPECT_TRUE(names.count("zip"));
  EXPECT_TRUE(names.count("tar"));
  EXPECT_FALSE(names.count("rar"))
      << "offered for creating, which unrar cannot";
  std::unique_ptr<Archiver> lha(archiver_for_type("lha"));
  EXPECT_EQ(names.count("lha") == 1, lha->can_create_archives())
      << "lha only where it can make archives";

  std::unique_ptr<Archiver> zip(archiver_for_mime("application/zip"));
  ASSERT_NE(zip, nullptr);
  EXPECT_STREQ(zip->archive_type(), "zip");
  EXPECT_EQ(archiver_for_mime("application/x-unknown"), nullptr);
  EXPECT_EQ(archiver_for_type("unknown"), nullptr);
}

TEST(Archivers, OpensACompressedFile) {
  // What is tested: The gzip, bzip2 and xz archivers opening a single
  // compressed file (a.txt.gz,
  //   a.txt.bz2, a.txt.xz), not a compressed tar archive.
  // Success criteria: open() succeeds and the listing has exactly one file,
  // a.txt, without
  //   folders.
  // Why it matters: A compressed file is the common case for these formats;
  // xz's listing (xz -l)
  //   is not gzip's, and its parser took one for the other and crashed on it.
  for (const char* type : {"gzip", "bzip2", "xz"}) {
    SCOPED_TRACE(type);
    std::unique_ptr<Archiver> archiver(archiver_for_type(type));
    ASSERT_NE(archiver, nullptr);
    if (archiver->init_check() == bzr_binary_missing) {
      continue;
    }

    const details::TempDirectory temp;
    write_file(temp.child("a.txt"), "alpha\n");
    const std::string program = std::string(type) == "bzip2" ? "bzip2" : type;
    ASSERT_EQ(
        system(("cd '" + temp.path() + "' && " + program + " a.txt").c_str()),
        0);
    const std::map<std::string, std::string> extensions = {
        {"gzip", ".gz"}, {"bzip2", ".bz2"}, {"xz", ".xz"}};
    const std::string extension = extensions.at(type);

    archiver->load_settings_menu();
    archiver->set_temp_directory_path(temp.path().c_str());
    entry_ref ref;
    ASSERT_EQ(get_ref_for_path(temp.child("a.txt" + extension).c_str(), &ref),
              B_OK);
    ASSERT_EQ(archiver->open(&ref), bzr_done);
    BList file_list;
    BList folder_list;
    archiver->fill_lists(&file_list, &folder_list);
    BList* files = nullptr;
    BList* folders = nullptr;
    archiver->get_lists(files, folders);
    ASSERT_EQ(files->CountItems(), 1);
    EXPECT_EQ(folders->CountItems(), 0);
    ListEntry* row = static_cast<HashEntry*>(files->ItemAt(0))->clv_item;
    ASSERT_NE(row, nullptr);
    EXPECT_STREQ(row->full_path.String(), "a.txt");
    delete row;
  }
}

TEST(Archivers, ZipKeepsComments) {
  // What is tested: The zip archiver's set_comment() and get_comment() on an
  // archive whose name
  //   holds shell syntax (we"ird $(touch pwned).zip).
  // Success criteria: Creating succeeds, the archiver supports comments, the
  // comment reads back
  //   as "Made by Beezer", and no file "pwned" appears.
  // Why it matters: Haiku's version set the comment through system(), so an
  // archive's name could
  //   run commands; the port must pass names as arguments, and the comment the
  //   comment window shows must round-trip.
  std::unique_ptr<Archiver> zip(archiver_for_type("zip"));
  if (zip->init_check() != bzr_done) {
    GTEST_SKIP() << "zip, unzip or zipnote missing";
  }
  zip->load_settings_menu();

  // a name a shell would have run as a command (Haiku's version used system())
  const details::TempDirectory temp;
  write_file(temp.child("a.txt"), "alpha\n");
  const std::string archive = temp.child("we\"ird $(touch pwned).zip");
  BPath archive_path(archive.c_str());
  Message files;
  Message added;
  (void)files.add_string(path_field, "a.txt");
  ASSERT_EQ(zip->create(&archive_path, temp.path().c_str(), &files, &added,
                        nullptr, nullptr),
            bzr_done);

  ASSERT_TRUE(zip->supports_comment());
  auto comment = std::to_array("Made by Beezer");
  EXPECT_EQ(zip->set_comment(comment.data(), temp.path().c_str()), bzr_done);
  char* read = nullptr;
  ASSERT_EQ(zip->get_comment(read), bzr_done);
  ASSERT_NE(read, nullptr);
  EXPECT_EQ(BString(read).Trim(), BString("Made by Beezer"));
  delete[] read;
  EXPECT_FALSE(BEntry(temp.child("pwned").c_str()).Exists());
  EXPECT_FALSE(BEntry("pwned").Exists());
}

}  // namespace

}  // namespace beezer

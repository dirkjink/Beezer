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
#include <File.h>
#include <Path.h>
#include <String.h>
#include <gtest/gtest.h>
#include <libngui/AppDefs.hpp>
#include <libngui/Looper.hpp>
#include <libngui/Menu.hpp>
#include <libngui/MenuItem.hpp>
#include <libngui/Message.hpp>
#include <libngui/Messenger.hpp>

#include <chrono>
#include <fstream>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <set>
#include <sstream>
#include <string>
#include <vector>

#include <sys/time.h>
#include <time.h>

namespace {

using namespace std::chrono_literals;

struct ArchiverCase {
  const char* type;
  const char* extension;
  bool canTest;
  bool canDelete;
  // how exactly the listing shows a date: lha shows the day only for files
  // older than half a year (as ls does)
  double datePrecision = 60;
};

std::ostream& operator<<(std::ostream& out, const ArchiverCase& archiver) {
  return out << archiver.type;
}

// The files every archive starts with, by their paths in the archive
const std::map<std::string, std::string> kFiles = {
    {"a.txt", "alpha\n"},
    {"dir/b.c", "int b;\n"},
    {"dir/sub/c.png", std::string("\x89PNG\r\n\x1a\n\0binary\0", 16)},
};

void WriteFile(const std::string& path, const std::string& content) {
  std::ofstream out(path, std::ios::binary);
  out << content;
}

std::string ReadFile(const std::string& path) {
  std::ifstream in(path, std::ios::binary);
  std::stringstream content;
  content << in.rdbuf();
  return content.str();
}

// Receives the archivers' progress messages, as Beezer's progress window.
class ProgressLooper : public BLooper {
 public:
  explicit ProgressLooper(std::shared_ptr<std::vector<std::string>> texts)
      : BLooper("progress"), fTexts(std::move(texts)) {}

  void MessageReceived(BMessage* message) override {
    if (message->what == BZR_UPDATE_PROGRESS) {
      static std::mutex lock;
      std::lock_guard<std::mutex> locker(lock);
      fTexts->emplace_back(message->GetString("text", ""));
      (void)message->SendReply(BMessage('DUMB'));
      return;
    }
    BLooper::MessageReceived(message);
  }

 private:
  std::shared_ptr<std::vector<std::string>> fTexts;
};

class ArchiverTest : public testing::TestWithParam<ArchiverCase> {
 protected:
  void SetUp() override {
    // A time zone with daylight saving time, so that the dates in summer test
    // the conversion of each program's listing (7-Zip 23 converts with today's
    // offset), also where the tests run in UTC
    if (const char* timeZone = getenv("TZ")) {
      fTimeZone = timeZone;
    }
    setenv("TZ", "Europe/Berlin", 1);
    tzset();

    fArchiver.reset(ArchiverForType(GetParam().type));
    ASSERT_NE(fArchiver, nullptr);
    if (fArchiver->InitCheck() == BZR_BINARY_MISSING) {
      GTEST_SKIP() << "the programs for " << GetParam().type << " are missing";
    }

    fArchiver->SetSettingsDirectoryPath(fTemp.Child("settings").c_str());
    fArchiver->LoadSettingsMenu();
    fArchiver->SetTempDirectoryPath(fTemp.Path().c_str());

    ASSERT_EQ(create_directory(fTemp.Child("source/dir/sub").c_str(), 0755),
              B_OK);
    for (const auto& [path, content] : kFiles) {
      WriteFile(fTemp.Child("source/" + path), content);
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
    fDate = mktime(&date);
    for (const auto& [path, content] : kFiles) {
      const struct timeval times[2] = {{fDate, 0}, {fDate, 0}};
      ASSERT_EQ(utimes(fTemp.Child("source/" + path).c_str(), times), 0);
    }
    fArchivePath = fTemp.Child(std::string("archive") + GetParam().extension);
  }

  // Creates the archive of the source directory's "a.txt" and "dir". An
  // archiver that cannot make archives (lha with lhasa) gets the ready-made one
  // of libbeezer/tests/data, with the same files and dates, and the test is
  // skipped without one.
  void Create(BMessenger* progress = nullptr) {
    if (fArchiver->CanCreateArchives() == false) {
      const std::string ready =
          std::string(BEEZER_TEST_DATA_DIR) + "/archive" + GetParam().extension;
      if (!BEntry(ready.c_str()).Exists()) {
        GTEST_SKIP() << GetParam().type << " cannot make archives here";
      }
      std::ofstream(fArchivePath, std::ios::binary) << ReadFile(ready);
      return;
    }

    BMessage files;
    (void)files.AddString(kPath, "a.txt");
    (void)files.AddString(kPath, "dir");
    BMessage added;
    BPath archivePath(fArchivePath.c_str());
    ASSERT_EQ(fArchiver->Create(&archivePath, fTemp.Child("source").c_str(),
                                &files, &added, progress, nullptr),
              BZR_DONE);
    EXPECT_TRUE(BEntry(fArchivePath.c_str()).Exists());
    EXPECT_GE(added.GetInfo(kPath).value_or(BFieldInfo{}).count, 3)
        << "the paths the program reported as added";
  }

  // Opens the archive and returns the paths of its files, and of its
  // folders in \a folders.
  std::set<std::string> List(std::set<std::string>* folders = nullptr,
                             std::map<std::string, time_t>* dates = nullptr) {
    std::unique_ptr<Archiver> archiver(ArchiverForType(GetParam().type));
    archiver->LoadSettingsMenu();
    archiver->SetTempDirectoryPath(fTemp.Child("list").c_str());
    (void)create_directory(fTemp.Child("list").c_str(), 0755);
    entry_ref ref;
    EXPECT_EQ(get_ref_for_path(fArchivePath.c_str(), &ref), B_OK);
    EXPECT_EQ(archiver->Open(&ref), BZR_DONE);
    BList fileList, folderList;
    archiver->FillLists(&fileList, &folderList);

    std::set<std::string> files;
    BList* allFiles;
    BList* allFolders;
    archiver->GetLists(allFiles, allFolders);
    for (int32 i = 0; i < allFiles->CountItems(); i++) {
      auto* entry = static_cast<HashEntry*>(allFiles->ItemAt(i));
      ListEntry* row = HashEntryRow(entry);
      EXPECT_NE(row, nullptr);
      if (row != nullptr) {
        files.insert(row->m_fullPath.String());
        if (dates != nullptr) {
          (*dates)[row->m_fullPath.String()] = row->m_timeValue;
        }
        EXPECT_FALSE(row->IsSuperItem());
        delete row;
      }
    }
    for (int32 i = 0; i < allFolders->CountItems(); i++) {
      auto* entry = static_cast<HashEntry*>(allFolders->ItemAt(i));
      ListEntry* row = HashEntryRow(entry);
      if (row != nullptr) {
        if (folders != nullptr) {
          folders->insert(row->m_fullPath.String());
        }
        EXPECT_TRUE(row->IsSuperItem());
        delete row;
      }
    }
    return files;
  }

  void TearDown() override {
    if (fTimeZone.has_value()) {
      setenv("TZ", fTimeZone->c_str(), 1);
    } else {
      unsetenv("TZ");
    }
    tzset();
  }

  static ListEntry* HashEntryRow(HashEntry* entry);

  TempDirectory fTemp;
  std::unique_ptr<Archiver> fArchiver;
  std::string fArchivePath;
  time_t fDate = 0;
  std::optional<std::string> fTimeZone;
};

}  // namespace

ListEntry* ArchiverTest::HashEntryRow(HashEntry* entry) {
  return entry->m_clvItem;
}

namespace {

TEST_P(ArchiverTest, CreatesListsAndExtracts) {
  // What is tested: Each archiver (zip, tar, gzip, bzip2, xz, 7zip, lha) with
  // the system's
  //   archive programs, skipped where they are missing: Create() of an archive
  //   of three files (one binary) in two folders (lha with lhasa, which cannot
  //   create, reads the ready-made libbeezer/tests/data/archive.lzh), listing
  //   it with Open() and FillLists(), and Extract() of all of it, in a time
  //   zone with daylight saving time.
  // Success criteria: Creating reports BZR_DONE and at least three added paths;
  // the listing holds
  //   exactly the three files and the folders "dir" and "dir/sub"; each file
  //   has the date that was set (within 60 s in local time, daylight saving
  //   time included; lha to the day, as it lists old files); the extracted
  //   files equal the originals byte for byte.
  // Why it matters: This is Beezer's core path, and it parses the text output
  // of the Linux
  //   programs, which differ from Haiku's; a changed output format would show a
  //   wrong or empty list or lose data while extracting.
  Create();
  if (IsSkipped()) {
    return;
  }

  std::set<std::string> folders;
  std::map<std::string, time_t> dates;
  EXPECT_EQ(List(&folders, &dates),
            (std::set<std::string>{"a.txt", "dir/b.c", "dir/sub/c.png"}));
  EXPECT_EQ(folders, (std::set<std::string>{"dir", "dir/sub"}));
  // the files' dates as the program lists them (to the minute at least)
  for (const auto& [path, date] : dates) {
    EXPECT_NEAR((double)date, (double)fDate, GetParam().datePrecision) << path;
  }

  ASSERT_EQ(create_directory(fTemp.Child("out").c_str(), 0755), B_OK);
  entry_ref archiveRef, outRef;
  ASSERT_EQ(get_ref_for_path(fArchivePath.c_str(), &archiveRef), B_OK);
  ASSERT_EQ(get_ref_for_path(fTemp.Child("out").c_str(), &outRef), B_OK);
  ASSERT_EQ(fArchiver->Open(&archiveRef), BZR_DONE);
  EXPECT_EQ(fArchiver->Extract(&outRef, nullptr, nullptr, nullptr), BZR_DONE);
  for (const auto& [path, content] : kFiles) {
    EXPECT_EQ(ReadFile(fTemp.Child("out/" + path)), content) << path;
  }
}

TEST_P(ArchiverTest, ExtractsWithEverySetting) {
  // What is tested: Extract() after every item of the archiver's settings menu
  // that is not in a
  //   radio menu has been flipped, submenus included.
  // Success criteria: Opening and extracting still report BZR_DONE and a.txt
  // has its content. Why it matters: The settings become options of the archive
  // programs; an option Haiku's
  //   program had and the Linux one has not (unzip, for one) would make every
  //   extraction with that setting fail.
  BMenu* menu = fArchiver->SettingsMenu();
  if (menu == nullptr) {
    GTEST_SKIP() << GetParam().type << " has no settings";
  }
  Create();
  if (IsSkipped()) {
    return;
  }

  // every item that is not in a radio menu turned the other way (Haiku's unzip
  // had options Linux' has not)
  std::vector<BMenu*> menus = {menu};
  while (!menus.empty()) {
    BMenu* current = menus.back();
    menus.pop_back();
    for (int32 i = 0; i < current->CountItems(); i++) {
      BMenuItem* item = current->ItemAt(i);
      if (item->Submenu() != nullptr) {
        menus.push_back(item->Submenu());
      } else if (!current->IsRadioMode()) {
        item->SetMarked(!item->IsMarked());
      }
    }
  }

  ASSERT_EQ(create_directory(fTemp.Child("out").c_str(), 0755), B_OK);
  entry_ref archiveRef, outRef;
  ASSERT_EQ(get_ref_for_path(fArchivePath.c_str(), &archiveRef), B_OK);
  ASSERT_EQ(get_ref_for_path(fTemp.Child("out").c_str(), &outRef), B_OK);
  ASSERT_EQ(fArchiver->Open(&archiveRef), BZR_DONE);
  EXPECT_EQ(fArchiver->Extract(&outRef, nullptr, nullptr, nullptr), BZR_DONE);
  EXPECT_EQ(ReadFile(fTemp.Child("out/a.txt")), "alpha\n");
}

TEST_P(ArchiverTest, ExtractsManyFilesWithoutProgress) {
  // What is tested: Create() and Extract() of an archive of 1500 files with
  // long names, without a
  //   progress messenger, for the archivers that can make archives.
  // Success criteria: Both report BZR_DONE and the last file is extracted with
  // its content. Why it matters: The programs print a line per file, more than
  // a pipe holds; if Beezer did not
  //   read their output while nobody watches the progress, the program would
  //   block on the full pipe and the operation would hang.
  if (fArchiver->CanCreateArchives() == false) {
    GTEST_SKIP() << GetParam().type << " cannot make archives here";
  }

  // more output than a pipe holds: the programs print a line per file
  ASSERT_EQ(create_directory(fTemp.Child("many/files").c_str(), 0755), B_OK);
  for (int i = 0; i < 1500; i++) {
    WriteFile(fTemp.Child("many/files/a-file-with-a-rather-long-name-" +
                          std::to_string(i)),
              "x");
  }
  BMessage files, added;
  (void)files.AddString(kPath, "files");
  BPath archivePath(fArchivePath.c_str());
  ASSERT_EQ(fArchiver->Create(&archivePath, fTemp.Child("many").c_str(), &files,
                              &added, nullptr, nullptr),
            BZR_DONE);

  ASSERT_EQ(create_directory(fTemp.Child("out").c_str(), 0755), B_OK);
  entry_ref archiveRef, outRef;
  ASSERT_EQ(get_ref_for_path(fArchivePath.c_str(), &archiveRef), B_OK);
  ASSERT_EQ(get_ref_for_path(fTemp.Child("out").c_str(), &outRef), B_OK);
  ASSERT_EQ(fArchiver->Open(&archiveRef), BZR_DONE);
  EXPECT_EQ(fArchiver->Extract(&outRef, nullptr, nullptr, nullptr), BZR_DONE);
  EXPECT_EQ(
      ReadFile(fTemp.Child("out/files/a-file-with-a-rather-long-name-1499")),
      "x");
}

TEST_P(ArchiverTest, ExtractsSelectedFilesWithProgress) {
  // What is tested: Extract() of a selection (dir/b.c) with a progress looper
  // that answers the
  //   progress messages as Beezer's progress window does.
  // Success criteria: The extraction reports BZR_DONE; the progress got exactly
  // one text, "b.c";
  //   dir/b.c is extracted with its content and a.txt is not.
  // Why it matters: Extracting the selected entries is a main window command;
  // extracting more
  //   would overwrite files the user did not ask for, and the progress window
  //   counts on one message per file.
  Create();
  if (IsSkipped()) {
    return;
  }

  auto texts = std::make_shared<std::vector<std::string>>();
  BMessenger progress = *BLooper::Run(std::make_unique<ProgressLooper>(texts));

  ASSERT_EQ(create_directory(fTemp.Child("out").c_str(), 0755), B_OK);
  entry_ref archiveRef, outRef;
  ASSERT_EQ(get_ref_for_path(fArchivePath.c_str(), &archiveRef), B_OK);
  ASSERT_EQ(get_ref_for_path(fTemp.Child("out").c_str(), &outRef), B_OK);
  ASSERT_EQ(fArchiver->Open(&archiveRef), BZR_DONE);
  BMessage selection;
  (void)selection.AddString(kPath, "dir/b.c");
  volatile bool cancel = false;
  EXPECT_EQ(fArchiver->Extract(&outRef, &selection, &progress, &cancel),
            BZR_DONE);

  (void)progress.SendMessage(kQuitRequested);
  progress.WaitForLooperQuit();

  EXPECT_EQ(*texts, std::vector<std::string>{"b.c"});
  EXPECT_EQ(ReadFile(fTemp.Child("out/dir/b.c")), "int b;\n");
  EXPECT_FALSE(BEntry(fTemp.Child("out/a.txt").c_str()).Exists());
}

TEST_P(ArchiverTest, DeletesAndAdds) {
  // What is tested: Delete() of a.txt and Add() of a new file to an existing
  // archive, for the
  //   archivers that can delete and add (lha cannot with lhasa).
  // Success criteria: Both report BZR_DONE; after deleting, the listing holds
  // only dir/b.c and
  //   dir/sub/c.png; Add() reports "new.txt" as added and the listing then has
  //   it too.
  // Why it matters: Beezer edits archives in place; a wrong delete would remove
  // other entries,
  //   and an add that is not reported would leave the window's list out of step
  //   with the archive.
  if (!GetParam().canDelete || fArchiver->CanDeleteFiles() == false ||
      fArchiver->CanAddFiles() == false) {
    GTEST_SKIP() << GetParam().type << " cannot delete or add here";
  }
  Create();
  if (IsSkipped()) {
    return;
  }

  entry_ref archiveRef;
  ASSERT_EQ(get_ref_for_path(fArchivePath.c_str(), &archiveRef), B_OK);
  ASSERT_EQ(fArchiver->Open(&archiveRef), BZR_DONE);
  BMessage doomed;
  (void)doomed.AddString(kPath, "a.txt");
  char* output = nullptr;
  EXPECT_EQ(fArchiver->Delete(output, &doomed, nullptr, nullptr), BZR_DONE);
  delete[] output;
  EXPECT_EQ(List(), (std::set<std::string>{"dir/b.c", "dir/sub/c.png"}));

  WriteFile(fTemp.Child("source/new.txt"), "new\n");
  BMessage files;
  (void)files.AddString(kPath, "new.txt");
  BMessage added;
  EXPECT_EQ(fArchiver->Add(false, fTemp.Child("source").c_str(), &files, &added,
                           nullptr, nullptr),
            BZR_DONE);
  EXPECT_EQ(added.GetString(kPath, ""), "new.txt");
  EXPECT_EQ(List(),
            (std::set<std::string>{"dir/b.c", "dir/sub/c.png", "new.txt"}));
}

TEST_P(ArchiverTest, Tests) {
  // What is tested: Test(), the integrity check, of a newly created archive.
  // Success criteria: Archivers that can test report BZR_DONE (on failure the
  // program's output is
  //   shown); tar, which cannot, reports BZR_NOT_SUPPORTED.
  // Why it matters: "Test" tells the user whether an archive is intact; a false
  // failure alarms, a
  //   false success hides damage, and an unsupported test must be reported as
  //   such.
  Create();
  if (IsSkipped()) {
    return;
  }
  entry_ref archiveRef;
  ASSERT_EQ(get_ref_for_path(fArchivePath.c_str(), &archiveRef), B_OK);
  ASSERT_EQ(fArchiver->Open(&archiveRef), BZR_DONE);

  char* output = nullptr;
  const status_t result = fArchiver->Test(output, nullptr, nullptr);
  if (GetParam().canTest) {
    EXPECT_EQ(result, BZR_DONE) << (output != nullptr ? output : "");
  } else {
    EXPECT_EQ(result, BZR_NOT_SUPPORTED);
  }
  delete[] output;
}

TEST_P(ArchiverTest, KeepsItsSettings) {
  // What is tested: SaveSettingsMenu() and LoadSettingsMenu() in a new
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
  BMenu* menu = fArchiver->SettingsMenu();
  if (menu == nullptr) {
    GTEST_SKIP() << GetParam().type << " has no settings";
  }

  // an item that is not marked, one of a radio menu (the compression levels)
  // and, if there are any, one that is checked by itself
  BMenuItem* chosen = nullptr;
  BMenuItem* toggled = nullptr;
  std::vector<BMenu*> menus = {menu};
  while (!menus.empty()) {
    BMenu* current = menus.back();
    menus.pop_back();
    for (int32 i = 0; i < current->CountItems(); i++) {
      BMenuItem* item = current->ItemAt(i);
      if (item->Submenu() != nullptr) {
        menus.push_back(item->Submenu());
      } else if (item->IsMarked()) {
        continue;
      } else if (current->IsRadioMode() && chosen == nullptr) {
        chosen = item;
      } else if (!current->IsRadioMode() && toggled == nullptr) {
        toggled = item;
      }
    }
  }
  ASSERT_TRUE(chosen != nullptr || toggled != nullptr);
  std::vector<std::string> labels;
  for (BMenuItem* item : {chosen, toggled}) {
    if (item != nullptr) {
      item->SetMarked(true);
      labels.push_back(item->Label());
    }
  }
  ASSERT_EQ(create_directory(fTemp.Child("settings").c_str(), 0755), B_OK);
  fArchiver->SaveSettingsMenu();

  std::unique_ptr<Archiver> again(ArchiverForType(GetParam().type));
  again->SetSettingsDirectoryPath(fTemp.Child("settings").c_str());
  again->LoadSettingsMenu();
  ASSERT_NE(again->SettingsMenu(), nullptr);
  for (const std::string& label : labels) {
    ASSERT_NE(again->SettingsMenu()->FindItem(label), nullptr);
    EXPECT_TRUE(again->SettingsMenu()->FindItem(label)->IsMarked()) << label;
  }
  if (chosen != nullptr) {
    // the radio menu has one mark
    BMenu* radio = again->SettingsMenu()->FindItem(labels.front())->Menu();
    int32 marked = 0;
    for (int32 i = 0; i < radio->CountItems(); i++) {
      marked += radio->ItemAt(i)->IsMarked() ? 1 : 0;
    }
    EXPECT_EQ(marked, 1);
  }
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
  // What is tested: ArchiversInstalled() (the types Beezer offers for
  // creating),
  //   ArchiverForMime() and ArchiverForType().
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
  BList types = ArchiversInstalled(&extensions);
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
  std::unique_ptr<Archiver> lha(ArchiverForType("lha"));
  EXPECT_EQ(names.count("lha") == 1, lha->CanCreateArchives())
      << "lha only where it can make archives";

  std::unique_ptr<Archiver> zip(ArchiverForMime("application/zip"));
  ASSERT_NE(zip, nullptr);
  EXPECT_STREQ(zip->ArchiveType(), "zip");
  EXPECT_EQ(ArchiverForMime("application/x-unknown"), nullptr);
  EXPECT_EQ(ArchiverForType("unknown"), nullptr);
}

TEST(Archivers, OpensACompressedFile) {
  // What is tested: The gzip, bzip2 and xz archivers opening a single
  // compressed file (a.txt.gz,
  //   a.txt.bz2, a.txt.xz), not a compressed tar archive.
  // Success criteria: Open() succeeds and the listing has exactly one file,
  // a.txt, without
  //   folders.
  // Why it matters: A compressed file is the common case for these formats;
  // xz's listing (xz -l)
  //   is not gzip's, and its parser took one for the other and crashed on it.
  for (const char* type : {"gzip", "bzip2", "xz"}) {
    SCOPED_TRACE(type);
    std::unique_ptr<Archiver> archiver(ArchiverForType(type));
    ASSERT_NE(archiver, nullptr);
    if (archiver->InitCheck() == BZR_BINARY_MISSING) {
      continue;
    }

    TempDirectory temp;
    WriteFile(temp.Child("a.txt"), "alpha\n");
    const std::string program = std::string(type) == "bzip2" ? "bzip2" : type;
    ASSERT_EQ(
        system(("cd '" + temp.Path() + "' && " + program + " a.txt").c_str()),
        0);
    const std::string extension = std::string(type) == "gzip"    ? ".gz"
                                  : std::string(type) == "bzip2" ? ".bz2"
                                                                 : ".xz";

    archiver->LoadSettingsMenu();
    archiver->SetTempDirectoryPath(temp.Path().c_str());
    entry_ref ref;
    ASSERT_EQ(get_ref_for_path(temp.Child("a.txt" + extension).c_str(), &ref),
              B_OK);
    ASSERT_EQ(archiver->Open(&ref), BZR_DONE);
    BList fileList, folderList;
    archiver->FillLists(&fileList, &folderList);
    BList* files;
    BList* folders;
    archiver->GetLists(files, folders);
    ASSERT_EQ(files->CountItems(), 1);
    EXPECT_EQ(folders->CountItems(), 0);
    ListEntry* row = static_cast<HashEntry*>(files->ItemAt(0))->m_clvItem;
    ASSERT_NE(row, nullptr);
    EXPECT_STREQ(row->m_fullPath.String(), "a.txt");
    delete row;
  }
}

TEST(Archivers, ZipKeepsComments) {
  // What is tested: The zip archiver's SetComment() and GetComment() on an
  // archive whose name
  //   holds shell syntax (we"ird $(touch pwned).zip).
  // Success criteria: Creating succeeds, the archiver supports comments, the
  // comment reads back
  //   as "Made by Beezer", and no file "pwned" appears.
  // Why it matters: Haiku's version set the comment through system(), so an
  // archive's name could
  //   run commands; the port must pass names as arguments, and the comment the
  //   comment window shows must round-trip.
  std::unique_ptr<Archiver> zip(ArchiverForType("zip"));
  if (zip->InitCheck() != BZR_DONE) {
    GTEST_SKIP() << "zip, unzip or zipnote missing";
  }
  zip->LoadSettingsMenu();

  // a name a shell would have run as a command (Haiku's version used system())
  TempDirectory temp;
  WriteFile(temp.Child("a.txt"), "alpha\n");
  const std::string archive = temp.Child("we\"ird $(touch pwned).zip");
  BPath archivePath(archive.c_str());
  BMessage files, added;
  (void)files.AddString(kPath, "a.txt");
  ASSERT_EQ(zip->Create(&archivePath, temp.Path().c_str(), &files, &added,
                        nullptr, nullptr),
            BZR_DONE);

  ASSERT_TRUE(zip->SupportsComment());
  char comment[] = "Made by Beezer";
  EXPECT_EQ(zip->SetComment(comment, temp.Path().c_str()), BZR_DONE);
  char* read = nullptr;
  ASSERT_EQ(zip->GetComment(read), BZR_DONE);
  ASSERT_NE(read, nullptr);
  EXPECT_EQ(BString(read).Trim(), BString("Made by Beezer"));
  delete[] read;
  EXPECT_FALSE(BEntry(temp.Child("pwned").c_str()).Exists());
  EXPECT_FALSE(BEntry("pwned").Exists());
}

}  // namespace

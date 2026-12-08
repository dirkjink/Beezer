/*
 * Copyright 2026, Beezer contributors.
 * Distributed under the terms of the MIT License.
 */

// Beezer installed (cmake --install --component beezer,
// cmake/BeezerInstall.cmake): where the files go, that the installed program
// finds what it loads, and the desktop files the desktop reads.

#include <gtest/gtest.h>

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#include <sys/wait.h>
#include <beezer/bitmap_pool.hpp>
#include <beezer/private/temp_directory.hpp>

namespace {

namespace fs = std::filesystem;

std::string Quoted(const std::string& text) {
  std::string quoted = "'";
  for (char c : text) {
    quoted += c == '\'' ? std::string("'\\''") : std::string(1, c);
  }
  return quoted + "'";
}

// Runs a shell command; its output goes to <output>
int RunCommand(const std::string& command, const std::string& output) {
  const int status =
      std::system((command + " > " + Quoted(output) + " 2>&1").c_str());
  return WIFEXITED(status) ? WEXITSTATUS(status) : -1;
}

std::string ReadFile(const std::string& path) {
  std::ifstream file(path);
  std::stringstream text;
  text << file.rdbuf();
  return text.str();
}

// Whether a program is on the PATH
bool HaveProgram(const std::string& name) {
  return std::system(("command -v " + name + " > /dev/null 2>&1").c_str()) == 0;
}

// The build installed below a fresh prefix
class Installation : public testing::Test {
 protected:
  void SetUp() override {
    fPrefix = fs::path(fTemp.Path()) / "prefix";
    const std::string log = fTemp.Child("install.log");
    ASSERT_EQ(RunCommand(Quoted(BEEZER_CMAKE_COMMAND) + " --install " +
                             Quoted(BEEZER_BINARY_DIR) +
                             " --component beezer --prefix " +
                             Quoted(fPrefix.string()),
                         log),
              0)
        << ReadFile(log);
  }

  std::string AppFile(const std::string& directory,
                      const std::string& extension) const {
    return (fPrefix / directory / (std::string(BEEZER_APP_ID) + extension))
        .string();
  }

  TempDirectory fTemp;
  fs::path fPrefix;
};

TEST(DataDirectory, IsBesideTheProgramInTheBuildTree) {
  // What is tested: BitmapPool::DataDirectory() for a program with icons/beezer
  // beside it, as
  //   the build puts them, and for one without.
  // Success criteria: Beside the program it is the program's directory;
  // otherwise it is the
  //   installation's share/beezer, reached from the program's directory.
  // Why it matters: The same program runs from the build tree, from the
  // unpacked release and
  //   installed; it finds its icons, pictures and manual in each place only if
  //   this choice is right.
  TempDirectory temp;
  const fs::path build = fs::path(temp.Path()) / "build";
  fs::create_directories(build / "icons" / "beezer");
  EXPECT_EQ(BitmapPool::DataDirectory(build), build);

  const fs::path bin = fs::path(temp.Path()) / "usr" / "bin";
  fs::create_directories(bin);
  EXPECT_EQ(BitmapPool::DataDirectory(bin),
            (bin / BEEZER_DATA_FROM_PROGRAM).lexically_normal());
}

TEST_F(Installation, PutsWhatBeezerLoadsWhereTheProgramLooks) {
  // What is tested: cmake --install into an empty prefix, and
  // BitmapPool::DataDirectory() for
  //   the installed program.
  // Success criteria: bin/beezer is an executable; share/beezer holds Beezer's
  // and Haiku's
  //   icons, the pictures and the manual; DataDirectory() of bin is exactly
  //   that share/beezer; the licenses of Beezer, NewGUI with its fonts, Haiku,
  //   OpenTracker and the vcpkg ports are in share/doc/beezer/licenses; nothing
  //   else is installed.
  // Why it matters: An installed Beezer without its icons, pictures or manual
  // shows empty
  //   buttons and an empty help; a missing license breaks the terms of what is
  //   built in; files outside these places (NewGUI's headers, vcpkg's
  //   libraries) would clutter the system.
  const fs::path program = fPrefix / "bin" / "beezer";
  ASSERT_TRUE(fs::is_regular_file(program));
  EXPECT_NE(fs::status(program).permissions() & fs::perms::owner_exec,
            fs::perms::none);

  const fs::path data = fPrefix / "share" / "beezer";
  EXPECT_EQ(BitmapPool::DataDirectory(program.parent_path()), data);
  for (const char* file :
       {"icons/beezer/Toolbar_Add.svg", "icons/haiku/Alert_Warning.svg",
        "icons/haiku/flags/DE Germany.svg", "images/AboutBox.png",
        "images/BarberPole.png", "docs/Index.html"}) {
    EXPECT_TRUE(fs::is_regular_file(data / file)) << file;
  }

  const fs::path licenses = fPrefix / "share" / "doc" / "beezer" / "licenses";
  for (const char* file :
       {"Beezer.txt", "NewGUI.txt", "NewGUI-fonts-Noto.txt",
        "NewGUI-fonts-Liberation.txt", "Haiku.md", "OpenTracker.txt",
        "vcpkg/skia.txt", "vcpkg/sdl3.txt"}) {
    EXPECT_TRUE(fs::is_regular_file(licenses / file)) << file;
  }
  EXPECT_FALSE(fs::exists(licenses / "vcpkg" / "gtest.txt"));

  // The paths are joined with the application id
  // NOLINTBEGIN(bugprone-suspicious-missing-comma)
  const std::vector<std::string> places = {
      "bin/beezer",
      "share/beezer/",
      "share/doc/beezer/",
      "share/applications/" BEEZER_APP_ID ".desktop",
      "share/metainfo/" BEEZER_APP_ID ".metainfo.xml",
      "share/icons/hicolor/scalable/apps/" BEEZER_APP_ID ".svg"};
  // NOLINTEND(bugprone-suspicious-missing-comma)
  for (const auto& entry : fs::recursive_directory_iterator(fPrefix)) {
    if (entry.is_directory()) {
      continue;
    }
    const std::string path = entry.path().lexically_relative(fPrefix).string();
    bool known = false;
    for (const std::string& place : places) {
      known = known || path.starts_with(place);
    }
    EXPECT_TRUE(known) << path;
  }
}

TEST_F(Installation, GivesTheDesktopValidFilesUnderOneId) {
  // What is tested: The installed desktop file, AppStream metadata and icon,
  // with the
  //   validators of freedesktop.org and AppStream when they are there (CI
  //   installs them).
  // Success criteria: All three are named by the app ID the program gives its
  // windows; the
  //   desktop file names that icon and starts beezer; the metadata names this
  //   version and the desktop file; desktop-file-validate and appstreamcli
  //   validate accept them.
  // Why it matters: The desktop finds Beezer's menu entry, icon and window by
  // that one ID; a
  //   file that fails validation is ignored by menus and software centers, and
  //   a wrong version in the metadata misinforms them.
  const std::string desktop = AppFile("share/applications", ".desktop");
  const std::string metainfo = AppFile("share/metainfo", ".metainfo.xml");
  ASSERT_TRUE(fs::is_regular_file(desktop));
  ASSERT_TRUE(fs::is_regular_file(metainfo));
  EXPECT_TRUE(fs::is_regular_file(
      AppFile("share/icons/hicolor/scalable/apps", ".svg")));

  const std::string entry = ReadFile(desktop);
  EXPECT_NE(entry.find("\nIcon=" BEEZER_APP_ID "\n"), std::string::npos);
  EXPECT_NE(entry.find("\nExec=beezer %F\n"), std::string::npos);
  const std::string component = ReadFile(metainfo);
  EXPECT_NE(component.find("<id>" BEEZER_APP_ID "</id>"), std::string::npos);
  EXPECT_NE(component.find("<launchable type=\"desktop-id\">" BEEZER_APP_ID
                           ".desktop"),
            std::string::npos);
  EXPECT_NE(component.find("<release version=\"" BEEZER_VERSION "\""),
            std::string::npos);

  const bool desktopValidator = HaveProgram("desktop-file-validate");
  const bool appStreamValidator = HaveProgram("appstreamcli");
  const std::string log = fTemp.Child("validate.log");
  if (desktopValidator) {
    EXPECT_EQ(RunCommand("desktop-file-validate " + Quoted(desktop), log), 0)
        << ReadFile(log);
  }
  if (appStreamValidator) {
    EXPECT_EQ(
        RunCommand("appstreamcli validate --no-net " + Quoted(metainfo), log),
        0)
        << ReadFile(log);
  }
  if (!desktopValidator || !appStreamValidator) {
    GTEST_SKIP() << "desktop-file-validate or appstreamcli missing "
                    "(desktop-file-utils, appstream)";
  }
}

}  // namespace

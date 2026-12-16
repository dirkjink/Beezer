# Beezer

[![Build](https://github.com/dirkjink/Beezer/actions/workflows/build.yml/badge.svg?branch=master)](https://github.com/dirkjink/Beezer/actions/workflows/build.yml)
[![CodeQL](https://github.com/dirkjink/Beezer/actions/workflows/codeql.yml/badge.svg?branch=master)](https://github.com/dirkjink/Beezer/actions/workflows/codeql.yml)
[![OpenSSF Scorecard](https://api.scorecard.dev/projects/github.com/dirkjink/Beezer/badge)](https://scorecard.dev/viewer/?uri=github.com/dirkjink/Beezer)
[![Coverage](https://dirkjink.github.io/Beezer/coverage/badge.svg)](https://dirkjink.github.io/Beezer/coverage/)
[![Docs](https://github.com/dirkjink/Beezer/actions/workflows/docs.yml/badge.svg?branch=master)](https://dirkjink.github.io/Beezer/)

Beezer is an archive manager that can extract and browse, create and add to archive files and also split and rejoin them.
It extracts 7zip, bzip2, gzip, lha, rar, tar, xz and zip files and creates 7zip, bzip2, gzip, tar and zip archives.

![Beezer](docs/images/Beezer.png)

## Port to NewGUI

Beezer is being ported from Haiku to [NewGUI](https://github.com/dirkjink/NewGUI), a
cross-platform UI toolkit modeled on Haiku's Interface Kit, starting with Linux.
The Haiku build is gone, and so is what only it needed: Beezer's old `ColumnListView` (now
NewGUI's `ColumnListView`), `SplitPane` (`SplitView`), `URLView`, the `JoinerStub`, the
resource file `Beezer.rdef` and the Tracker add-on (now `beezer --create`); Haiku's version stays
in the Git history.

The repository is a CMake workspace of three packages in the layout of
[P1204R0](https://wg21.link/P1204R0), following the template
[cmake-canonical](https://github.com/dirkjink/cmake-canonical): each package builds, tests and
installs on its own or together with the others. The rules are in [CONVENTION.md](CONVENTION.md)
(with Beezer's deviations in the section "Beezer"), the structure on one page in
[docs/project-structure.md](docs/project-structure.md).

| Part | Contents |
|---|---|
| `external/NewGUI` | the toolkit, as a git submodule; Beezer builds its package `libngui` along |
| [`libhaiku_kits`](libhaiku_kits/README.md) | Haiku's Storage Kit and `BString`/`BList`, as Haiku builds them on Linux, plus threads and teams (`haiku_kits::haiku_kits`); Haiku's tree unchanged, so that it stays comparable with Haiku |
| `libbeezer` | the core without windows (`beezer::beezer`): `Archiver`, `PipeMgr`, lists and the archivers for 7z, bzip2, gzip, lha, rar, tar, xz and zip (`libbeezer/archivers`), linked in instead of add-ons; plus their fuzz targets |
| `beezer` | the program: application, startup, about and main window with the archive list (NewGUI's `ColumnListView`), tool bar and info bar, log, progress and status windows |
| `beezer/data/icons/beezer` | Beezer's icons as SVG, converted from the Icon-O-Matic files in `beezer/data/icons/iom` ([README](beezer/data/icons/beezer/README.md)) |
| `beezer/data/images` | the images that Haiku's version kept as PNG resources in `Beezer.rdef` |
| `beezer/tests/snapshots` | reference images of the windows (NewGUI's test kit, headless with Skia); `--update-snapshots` renews them |
| `docs/history` | Haiku's old documents and the installer script |

The unit tests are `<Name>.test.cpp` next to the code, the fuzz targets `<Name>.fuzz.cpp`
([beezer/tests/README.md](beezer/tests/README.md)).

The main window opens,
lists, extracts (everything or the selection), tests, deletes from archives and adds to them, with
the questions of Haiku's version; it opens files with `xdg-open` and reaches the trash through
`gio trash`. Entries can be dragged to the file manager (Beezer first extracts them to a temporary
directory), files dropped on the list go into the folder of the row.
Beezer creates new archives through the system's save dialog; the extension of the name decides
the type (without a known extension, the default type), then the add dialog picks the files.
Comments (shown on opening if the archive has one), the archive info and the password (for 7z and
rar) work as in Haiku's version; the add dialog has no password field, as the system's dialog takes
no views of its own (the password set under "File" applies there too).
The search selects entries by start, end, part, wildcards or regular expression in a column (with
`RegExString` from OpenTracker, as Haiku's version).
Beezer creates new folders in the archive inside the selected folder.
The preferences have their eight pages as in Haiku's version, without registering the file types
(Haiku's MIME database does not exist on Linux).
Splitting and joining files works as on Haiku; the "self-joining program" next to the pieces is a
shell script on Linux (`_Create_<Name>`) that joins them with `cat` (Haiku's `JoinerStub` was a
Haiku program with resources).

QuickCreate, a Tracker add-on on Haiku, is `beezer --create <files>`: it packs the files into an
archive in their folder (files from several folders under their common folder); without files, the
window waits for files dropped on it.

After building, the program is in `build/<preset>/beezer/beezer`, next to its icons, images and the
manual (`docs`, which "Help" opens); it opens the archives named on its command line. Installed, it
finds them in `share/beezer` next to its `bin` (see "Installing").
The archivers call the system's programs (`zip`/`unzip`/`zipnote`, `tar`, `gzip`, `bzip2`, `xz`,
`7za`, `lha`, `unrar`); their tests skip a format whose programs are missing. On today's
distributions, 7-Zip is 7-Zip 23 (instead of p7zip), which names its files only with `-bb1` and
converts times with today's offset to UTC; Beezer therefore lists in UTC.
The distributions' `lha` is lhasa, which only lists, tests and extracts: with it, Beezer does not
offer lha for creating and cannot add or delete anything. Beezer does not create rar archives
(`unrar` only extracts); Haiku's version offered rar anyway.

**Building** (CMake 3.28+, Ninja, GCC 13+ or Clang 19+, [vcpkg](https://github.com/microsoft/vcpkg)
with `VCPKG_ROOT`; the versions are in [docs/TOOLSET.md](docs/TOOLSET.md)):

```sh
git submodule update --init --recursive
cmake --preset dev
cmake --build --preset dev
ctest --preset dev
```

The presets ([CMakePresets.json](CMakePresets.json)):

| Preset | Purpose |
|---|---|
| `dev` | Debug, for development |
| `shared` | like `dev`, with shared libraries |
| `ci` | like the CI: warnings as errors, source paths stripped from the objects |
| `package` | the program as it ships: Release, stripped, without tests; the CI builds it with warnings as errors (`-DCMAKE_COMPILE_WARNING_AS_ERROR=ON`), because GCC warns about some code only at `-O3` |
| `multi` | Ninja Multi-Config, Debug and Release |
| `tidy` | with clang-tidy (`.clang-tidy`; CONVENTION.md, section "Beezer") |
| `asan` | with AddressSanitizer and UBSan |
| `docs` | coverage, test run with JUnit output and API reference, for the docs site |
| `fuzz` | the fuzz targets with libFuzzer (Clang) |

`ci`, `multi` and `docs` have a workflow that configures, builds and tests in one step
(`cmake --workflow --preset ci`); the others work like `dev`.

**Installing:** `cmake --install` lays Beezer out as a distribution does: the program in `bin`,
what it loads in `share/beezer`, plus the `.desktop` file (menu entry, "Open with" for the archive
types, action "Create archive"), the AppStream metadata, the icon and the licenses in
`share/doc/beezer/licenses` ([beezer/data/desktop](beezer/data/desktop/README.md)). The program finds
its files starting from `bin`, so the installation works under any prefix:

```sh
cmake --preset package
cmake --build --preset package
cmake --install build/package --component beezer --prefix ~/.local
# or: sudo cmake --install build/package --component beezer
```

The component `beezer` is the program; without it, CMake also installs the libraries with their
headers and CMake packages (for programs that use `libbeezer`). Without `--prefix`, the prefix is
`/usr/local`. The program's release archive is exactly this installation; unpacked, it runs from
its folder (`bin/beezer`) or is copied to `~/.local` or `/usr/local`.

**CI:** The workflow `Build` builds and tests every change with GCC 13 and 14 and Clang 19 and 20
(preset `ci`), plus with the sanitizers and clang-tidy, each package also on its own (against the
others installed), and checks that two builds at different paths are byte-identical. It checks the
formatting (`.clang-format`, [CONVENTION.md](CONVENTION.md)) and the spelling. It creates an
SBOM of everything that ships and checks it against [OSV](https://osv.dev/) (exceptions justified
in `osv-scanner.toml`); the fuzz targets run every night. CodeQL analyzes the code and the
workflows, OpenSSF Scorecard the setup of the repository. More in [SECURITY.md](SECURITY.md).

**Docs site:** [dirkjink.github.io/Beezer](https://dirkjink.github.io/Beezer/) with the test
evidence (every test with its result and rationale, see [beezer/tests/README.md](beezer/tests/README.md)),
the coverage report, the API reference of `libbeezer` (Doxygen) and Haiku's manual. The workflow
`Docs` builds it with `cmake --workflow --preset docs` (coverage, test run with JUnit output, API
reference) from every commit on `master`.

### Release

How a release is made is described in [docs/RELEASE.md](docs/RELEASE.md): a version commit
(`project(... VERSION x.y.z)` in the top-level `CMakeLists.txt` and in `beezer/CMakeLists.txt`,
`version-semver` in `vcpkg.json`; the window "About Beezer" shows the program's version), then a
release on GitHub with the tag `vX.Y.Z` on the merged commit in `master`. The workflow
`release.yml` attaches:

- `beezer-X.Y.Z.tar.gz`: the sources with NewGUI,
- `beezer-X.Y.Z-linux-x86_64.tar.gz`: the program (preset `package`, GCC 13), stripped and
  installed (`bin/`, `share/`: icons, images, manual, `.desktop` file, AppStream and the licenses
  of everything in it),
- `beezer-X.Y.Z.spdx.json`: the SBOM,
- `beezer-X.Y.Z.intoto.jsonl`: the SLSA provenance, signed with Sigstore.

All timestamps come from the tagged commit (`SOURCE_DATE_EPOCH`); the program is built twice at
different paths and compared before it is packed. Every copy can be rebuilt and checked against
the release asset, its origin with
[slsa-verifier](https://github.com/slsa-framework/slsa-verifier) (both in
[docs/RELEASE.md](docs/RELEASE.md)).

### What the port finds in NewGUI

Beezer is a trial port: where NewGUI falls short of what a Haiku application needs, it is noted
here and, once decided, goes to NewGUI as a PR.

| Gap | Status |
|---|---|
| The test kit exists only with NewGUI's own tests | option `NGUI_BUILD_TESTKIT` (today `LIBNGUI_BUILD_TESTKIT`), [NewGUI#233](https://github.com/dirkjink/NewGUI/pull/233) |
| No loading of image files (Haiku's `BTranslationUtils::GetBitmap()`) | open; for now, Beezer reads PNGs itself with libpng (`ImageLoader`) |
| `Label` (Haiku's `BStringView`) without its own text color (Haiku's `SetHighColor()`) | open; Beezer has a heading view of its own |
| No `B_NOT_MINIMIZABLE` | open; Beezer's about window is modal and does not need it |
| Children that a view creates in `attached_to_window()` were attached twice (assertion) | fixed in NewGUI ([NewGUI#235](https://github.com/dirkjink/NewGUI/pull/235)) |
| `ColumnListView` without Haiku's `InitiateDrag()`/`MessageDropped()` | added, [NewGUI#245](https://github.com/dirkjink/NewGUI/pull/245) |
| No `B_NOT_V_RESIZABLE` | open; Beezer's progress window can be resized vertically |
| No `BScreen` | open; new windows take Haiku's size for large screens, `move_on_screen()` keeps them on small ones |
| The test kit's `ViewRef::is_enabled()` knows only `Control`s | open; the tests ask Beezer's `ImageButton` directly |
| No app ID for the desktop (Wayland's `app_id`, X11's `WM_CLASS`); SDL took the program name, and Beezer called SDL itself for it | added, [NewGUI#296](https://github.com/dirkjink/NewGUI/pull/296): `Application::set_app_metadata()`, also for notifications (`desktop-entry`); Beezer no longer uses SDL itself |
| The icon converter did not read HVIF, the format of Beezer's program icon | added, [NewGUI#273](https://github.com/dirkjink/NewGUI/pull/273) |
| Items of a submenu could not be chosen with the mouse on X11 and Wayland: leaving a menu popup counted as a position on the menu bar | fixed in NewGUI ([NewGUI#276](https://github.com/dirkjink/NewGUI/pull/276)); Beezer's test chooses "Extract to" through the menus with the window system's events |
| On GNOME, a drop from Nautilus did not reach Beezer (Beezer runs there as an X11 program): Mutter sends an `XdndLeave` right after `XdndDrop`, which canceled the drop | fixed in NewGUI ([NewGUI#294](https://github.com/dirkjink/NewGUI/pull/294)) with an X11 test in Mutter's order |
| On X11, Beezer crashed when dragging out of a window (`BadWindow`): its own drag image under the pointer counted as the target and was closed a moment later | fixed in NewGUI ([NewGUI#295](https://github.com/dirkjink/NewGUI/pull/295)): its own popups are no target, and a vanished window no longer ends the program |
| `FilePanel` accepted filter patterns that SDL's dialogs reject (`*.zip`); the dialog silently failed | fixed in Beezer (#25) and NewGUI ([NewGUI#292](https://github.com/dirkjink/NewGUI/pull/292)): `show()` rejects them |

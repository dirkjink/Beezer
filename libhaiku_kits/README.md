# HaikuKits

Haiku's Storage Kit and the parts of the Support Kit that Beezer needs, for Linux. The library
`haiku_kits` (`haiku_kits::haiku_kits`) is not a reimplementation: it consists of Haiku's own code,
as Haiku builds it for its build tools on Linux (`libroot_build`, `libbe_build`).

**Source:** [Haiku](https://github.com/haiku/haiku), commit `b1d497bb69`, MIT license ([License.md](License.md), Haiku's file from that commit). The
directories here have the same paths as in Haiku's tree, so every file can be diffed against the
original. The first commit contains the unchanged copy.

| Here | From Haiku | Contents |
|---|---|---|
| `src/build/libroot/` | `src/build/libroot/` | the system calls (`_kern_*`) on top of POSIX, attributes as xattr, error codes, threads and teams |
| `src/build/libbe/storage/` | `src/build/libbe/storage/` | `BEntry`, `BDirectory`, `BFile`, `BNode`, `BNodeInfo`, `BStatable`, `BVolume` |
| `src/kits/storage/` | `src/kits/storage/` | `BPath`, `BSymLink`, `BEntryList`, `find_directory()` for `BPath` |
| `src/kits/support/` | `src/kits/support/` | `BString`, `BStringList`, `BList`, `BDataIO`/`BPositionIO`, `BFlattenable` |
| `headers/` | `headers/` | the headers these files need (`build/` before `os/` and `private/`) |

## Scope

Only what Beezer needs. Not included are node monitoring, queries, the MIME database,
`BAppFileInfo`, `BResources` and disk devices. Haiku's `BMessage`, `BBitmap`, `BMimeType`,
`BLocker`, `BMessenger`, `BLooper` and `BHandler` are left out as well: Beezer uses NewGUI's
counterparts (`ngui::Message`, `ngui::gfx::Bitmap`, `ngui::MimeType`, `ngui::Locker`,
`ngui::Messenger`, `ngui::Looper`, `ngui::Handler`). The kits' headers therefore declare none of
these classes, not even forward. Beezer's namespaces take in `ngui` with `using namespace ngui`;
`libhaiku_kits/tests/CoexistenceTest.cpp` checks that the kits' names and NewGUI's then stay
unambiguous and that the kits' `int32` and the like are the standard's types NewGUI's API uses.

## Usage

`target_link_libraries(<target> PRIVATE haiku_kits::haiku_kits)` brings everything Haiku's build
sets for its host code: `BeOSBuildCompatibility.h` is put in front of every source file, plus the
platform (`HAIKU_HOST_PLATFORM_LINUX`), attributes as xattr (`HAIKU_HOST_USE_XATTR`) and
`-Wno-multichar` for Haiku's type codes (`'PNG '`).

As in Haiku's host build, `errno` and the `E*` constants are Haiku's error codes, so that
`errno == ENOENT` and `strerror(B_ENTRY_NOT_FOUND)` work as Beezer knows them from Haiku. Unlike
there, the library does not redirect `close()`, `dup2()` and the other functions for file
descriptors to Haiku's descriptors for its users (`_HAIKU_BUILD_DONT_REMAP_FD_FUNCTIONS`): these
macros would also hit Beezer's pipes to the archive programs and every method of the same name,
such as `std::ofstream::close()`.

## Deviations from the original

Every deviation is commented with `Beezer:` in the code.

- **`find_directory()`** (`src/build/libroot/find_directory.cpp`): Haiku's host version puts all
  directories under the output directory of its build. This version maps them to the XDG
  directories: settings `$XDG_CONFIG_HOME` (otherwise `~/.config`), data `$XDG_DATA_HOME`, cache
  `$XDG_CACHE_HOME`, desktop from `user-dirs.dirs` (localized there, such as `~/Schreibtisch`),
  trash `$XDG_DATA_HOME/Trash/files`, temporary files `$TMPDIR` (otherwise `/tmp`).
- **Threads and teams** (`src/build/libroot/thread.cpp`): Haiku's host version has only dummies
  here, but Beezer starts threads for its archivers and the archive programs as processes.
  `spawn_thread()` creates a `std::thread` that starts suspended, as on Haiku: it runs with
  `resume_thread()` or with `wait_for_thread()`, which also returns its result. A running thread
  can be neither suspended nor killed from outside (`suspend_thread()` and `kill_thread()` return
  `B_NOT_ALLOWED`). Teams are processes, their ID is the process ID (threads have IDs from 2^30,
  above every Linux PID). For them, `wait_for_thread()` (exit status, `B_INTERRUPTED` after a
  signal), `resume_thread()`/`suspend_thread()` (`SIGCONT`/`SIGSTOP`), `kill_thread()`,
  `kill_team()` and `send_signal()` work, which `OS.h` now declares (on Haiku it is in
  `<signal.h>`). `get_system_info()` returns memory and processors. The semaphores (`sem.cpp`)
  stay Haiku's dummies for a single thread; Beezer needs none.
- **Icons:** `BNodeInfo` no longer has `GetIcon()`, `SetIcon()` and `GetTrackerIcon()`, `Mime.h`
  no `get_device_icon()` for a `BBitmap`. Icons come from NewGUI's `gfx::IconUtils`.
- **Headers without the Interface/App Kit:** `Path.h` and `NodeInfo.h` no longer include
  `Message.h`, only `TypeConstants.h`, which is what they needed from it. `Mime.h` no longer
  includes `MimeType.h`; `app_verb` is now there. `NodeMonitor.h` no longer declares
  `watch_node()` and the other functions with `BMessenger`.
- **`IWYU pragma: export`:** the headers in `headers/build/os/`, which only include their
  counterpart in `headers/os/` (`#include <../os/support/SupportDefs.h>`), mark that include
  with `// IWYU pragma: export`. clang-tidy's `misc-include-cleaner` then takes
  `<SupportDefs.h>` as the header of `int32`; without the comment it asked for the path of the
  header in `headers/os/`, which is not on the include path.
- **`min_c`/`max_c`** (`SupportDefs.h`) are defined as in NewGUI's `SupportDefs.h`, so that both
  headers can be included in any order without a warning.
- **`errno` per thread** (`errors.cpp`): the cache of the error mapping is `thread_local`. Haiku's
  build tools have one thread, Beezer's archivers run in threads of their own.
- **Shared tables with a lock:** for the same reason, the descriptor table (`fs_descriptors.cpp`)
  and the path cache of the directories (`fs.cpp`) are protected by a mutex, and the error mapping
  (`errors.cpp`) is filled with `std::call_once`. Otherwise, two windows opening archives at the
  same time corrupted the descriptor table.
- **Bug fixes:** for a descriptor without a path, the `*at()` functions in `fs.cpp` no longer pass
  `NULL` to `fstatat()`, `fchmodat()`, `fchownat()` and `utimensat()` (not allowed with glibc),
  but call `fstat()`, `fchmod()`, `fchown()` and `futimens()`. `snooze()` (`misc.cpp`) checked the
  result of `sleep()` for `< 0`, which is unsigned; `BVolume::SetTo()` checked `dev_t` for `>= 0`,
  which is unsigned on Linux.
  The attribute directory of a path (`fs_attr_untyped.cpp`) opens the file in one step with
  `O_NOFOLLOW` (`ELOOP` means a symlink, whose path it keeps) instead of first checking with
  `lstat()` and then opening with `open()`: in between, the file could be replaced by a symlink
  that `open()` would have followed.
- **Warnings:** the library builds with `-Wall -Wextra -Wpedantic` without warnings, with GCC and
  with Clang. For this, the names of unused parameters are commented out (`/*name*/`), the copy
  constructor of `BDirectory` initializes `BNode` explicitly, that of `BList` also
  `fResizeThreshold`, which `operator=()` reads (GCC 14 warns at `-O3`), the fields of the headers
  reserved for binary compatibility (`_reserved`, `_reservedData`, `fSecretEntry`) are
  `[[maybe_unused]]`, and the buffer in `BString::SetToFormatVarArgs()` has a constant size
  instead of a variable-length array. `BString` copies strings with `copy_up_to()` instead of
  `strncpy()`, which does the same: GCC warns in the optimized build (`-Wstringop-truncation`)
  when `strncpy()` copies exactly the length of the string and leaves out the null, which
  `BString` sets itself. `String.cpp` no longer has the two symbols for old Haiku programs
  (`__ls__7BStringR7BString`, `_ZN7BStringixEi`): they returned C++ types with C linkage, and
  Beezer's static library has no such programs to serve.
  `BeOSBuildCompatibility.h` writes the variadic macros for `open()`, `openat()` and `fcntl()`
  with `__VA_ARGS__` instead of GNU's named parameters (`openMode...`).

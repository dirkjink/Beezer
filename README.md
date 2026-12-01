# Beezer
Beezer is an archive manager that can extract and browse, create and add to archive files and also split and rejoin them. 
It extracts 7zip, bzip2, gzip, lha, rar, tar, xz and zip files and creates 7zip, bzip2, gzip, tar and zip archives.

![Beezer](Beezer.png)

## Port auf NewGUI

Beezer wird von Haiku auf [NewGUI](https://github.com/dirkjink/NewGUI) portiert, ein
plattformübergreifendes UI-Toolkit nach dem Vorbild von Haikus Interface Kit. Der Port wächst
schrittweise neben dem bisherigen Haiku-Build (`Source/CMakeLists.txt`) und zielt zunächst auf Linux.

| Teil | Inhalt |
|---|---|
| `external/NewGUI` | das Toolkit, als git-Submodule |
| [`Source/HaikuKits`](Source/HaikuKits/README.md) | Haikus Storage Kit und `BString`/`BList`, wie Haiku sie unter Linux baut, dazu Threads und Teams |
| `Source/BeezerCore.cmake` | der Kern ohne Fenster (`beezer_core`): `Archiver`, `PipeMgr`, Listen und die Archivierer für 7z, bzip2, gzip, lha, rar, tar, xz und zip, fest eingebunden statt als Add-ons |

Die Teile, die schon portiert sind, bauen nicht mehr mit dem Haiku-Build; die Fenster folgen.
Die Archivierer rufen die Programme des Systems auf (`zip`/`unzip`/`zipnote`, `tar`, `gzip`,
`bzip2`, `xz`, `7za`, `lha`, `unrar`); ihre Tests überspringen ein Format, dessen Programme
fehlen.

**Bauen** (CMake 3.27+, Ninja, GCC 13+ oder Clang 19+, [vcpkg](https://github.com/microsoft/vcpkg) mit `VCPKG_ROOT`):

```sh
git submodule update --init
cmake --preset debug
cmake --build --preset debug
ctest --preset debug
```

`cmake --workflow --preset ci` baut und testet in einem Schritt, mit Warnungen als Fehler;
das Preset `asan` baut mit AddressSanitizer und UBSan (`cmake --preset asan`,
`cmake --build --preset asan`, `ctest --preset asan`).

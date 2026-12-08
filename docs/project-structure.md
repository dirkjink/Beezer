# Projektstruktur auf einen Blick

Ein CMake-Workspace aus unabhängigen Paketen im Layout von
[P1204R0](https://wg21.link/P1204R0) (Canonical Project Structure),
übernommen aus der Vorlage
[cmake-canonical](https://github.com/dirkjink/cmake-canonical). Diese Seite
ist die Kurzfassung. Die Regeln für den Code und Beezers Abweichungen von der
Vorlage stehen in
[CONVENTION.md](https://github.com/dirkjink/Beezer/blob/master/CONVENTION.md)
(Abschnitt „Beezer“), die Gründe hinter dem Layout im
[CMake-Strukturleitfaden](cmake-project-structure-p1204r0-guide.md).

## Layout

```
Beezer/
├── CMakeLists.txt             # setzt die Pakete zusammen; trägt die Release-Version
├── CMakePresets.json          # Build-Politik: Warnungen, -Werror, statisch/gemeinsam, Sanitizer
├── vcpkg.json                 # die Abhängigkeiten aller Pakete, Testabhängigkeiten im Feature tests
├── vcpkg-configuration.json   # Baseline der Registry, Overlay-Ports aus external/NewGUI
├── external/NewGUI/           # Submodul: NewGUI, gebaut wird nur sein Paket libngui
├── libhaiku_kits/             # Bibliothekspaket: Haikus Storage und Support Kit
│   ├── headers/               # Haikus Header-Baum (<Entry.h>, <String.h>)
│   ├── src/                   # Haikus Quellen, mit Beezers Änderungen
│   └── tests/                 # Funktionstests (libhaiku_kits-tests.<Name>)
├── libbeezer/                 # Bibliothekspaket: der Kern, beezer::beezer
│   ├── CMakeLists.txt         # nennt jede Quelle und jeden Header
│   ├── libbeezer/             # Quellen und Header nebeneinander = Include-Präfix
│   │   ├── Archiver.hpp       # #include <libbeezer/Archiver.hpp>
│   │   ├── Archiver.cpp
│   │   ├── Archiver.test.cpp  # Unit-Test neben dem Code
│   │   └── archivers/         # die Archivierer, intern (FILE_SET private)
│   │       ├── ZipArchiver.cpp
│   │       └── ZipArchiver.fuzz.cpp   # Fuzz-Ziel neben dem Code
│   ├── fuzz/                  # Gerüst der Fuzz-Ziele, Korpora in fuzz/corpus/<Ziel>/
│   ├── tests/                 # Testdaten und Hilfen der Unit-Tests
│   ├── cmake/                 # Paketkonfiguration, API-Referenz
│   └── docs/                  # Startseite der API-Referenz
├── beezer/                    # Programmpaket: das Programm beezer
│   ├── beezer/                # Fenster als OBJECT-Bibliothek beezer_objects, main.cpp
│   │   ├── MainWindow.cpp
│   │   ├── MainWindow.test.cpp
│   │   └── RegExString/       # Open Trackers reguläre Ausdrücke, eigene Lizenz
│   ├── data/                  # Desktop-Datei, Icons, Bilder, Handbuch (HTML)
│   ├── tests/                 # Installationstest, Testhilfen, Snapshots
│   └── cmake/                 # Installation (Komponente beezer)
├── docs/                      # Projektdokumente, Quellen der Doku-Site
└── build/<preset>/            # alles, was ein Build erzeugt; ignoriert
```

## Regeln in Kürze

- **Das Paket ist die Einheit.** Es enthält eine Bibliothek oder ein
  Programm, hat ein eigenes `project()` und konfiguriert, baut, testet und
  installiert für sich. Die Abhängigkeiten: `libbeezer` baut auf `libngui` und
  `libhaiku_kits`, das Programm `beezer` auf `libbeezer`.
- **Includes immer mit dem Paket-Präfix**, auch im Paket selbst:
  `#include <libbeezer/Archiver.hpp>`, `#include <beezer/MainWindow.hpp>`,
  `#include <libngui/Window.hpp>`. Haikus Code behält seine eigenen Pfade
  (`#include <Entry.h>`), damit er mit Haiku vergleichbar bleibt.
- **Dateimengen entscheiden über die Sichtbarkeit:** öffentliche Header in
  `FILE_SET HEADERS`, generierte (`libbeezer/export.hpp`,
  `libbeezer/version.hpp`) in `generated`, interne (die Archivierer) in
  `private`, das nie installiert wird. Was nicht installiert wird, ist keine
  API.
- **Namen:** Ziel `libbeezer`, Datei `libbeezer.a`, Export und Alias
  `beezer::beezer`; Ziel `libhaiku_kits`, Alias `haiku_kits::haiku_kits`.
  Optionen `LIBBEEZER_*`, Export-Makro `LIBBEEZER_EXPORT` (verborgene
  Sichtbarkeit). Dateinamen folgen der Klasse in PascalCase, die Namen im Code
  Haikus Stil, ohne Namensraum.
- **Pakete kennen sich nur über den Exportnamen:**
  `if(NOT TARGET beezer::beezer) find_package(libbeezer ...)`. Derselbe Code
  funktioniert dann im Workspace und gegen eine Installation (Job
  `standalone`).
- **Build-Politik steht in den Presets, nicht in den CMake-Dateien der
  Pakete:** keine Warnungs-Flags, kein `-Werror`, kein `CMAKE_CXX_STANDARD`
  (C++23 über `target_compile_features`, wie NewGUI es verlangt).
- **Tests:**
  - Unit-Tests sind `*.test.cpp` neben dem Code, je Datei ein Testprogramm,
    benannt nach dem Pfad (`libbeezer.Archiver.test`,
    `beezer.MainWindow.test`); die Fenster-Tests vergleichen Snapshots aus
    `beezer/tests/snapshots/`;
  - Funktionstests nutzen nur die öffentliche API: Haikus Kits in
    `libhaiku_kits/tests/`, die Installation des Programms in
    `beezer/tests/installation/`;
  - die Archivierer lesen die Ausgabe fremder Programme und haben deshalb je
    ein Ziel `*.fuzz.cpp` mit `BEEZER_FUZZ_TARGET`; es läuft in jedem
    Testlauf als Regression über sein Korpus und nachts mit libFuzzer;
  - jeder Test beginnt mit einem Begründungsblock (*What is tested*,
    *Success criteria*, *Why it matters*), aus dem die Seite
    [Test-Nachweis](tests/test-evidence.md) entsteht.
- **Abhängigkeiten** kommen aus vcpkg (Manifest im Wurzelverzeichnis) und
  erreichen ein Paket nur über `find_package` ([vcpkg](VCPKG.md)).
- **Submodule:** nur `external/NewGUI`, mit relativer URL und nur vom
  Workspace eingebunden. Abweichend von der Vorlage steht es bis zu NewGUIs
  nächstem Release auf einem Commit von `main`
  ([THIRD_PARTY.md](THIRD_PARTY.md)). Keine Änderungen darin; der Workspace
  prüft es weder gegen die Konventionen noch mit seinen Warnungen.
- **Fremder Code im Baum:** Haikus Code in `libhaiku_kits` und Open Trackers
  Code in `beezer/beezer/RegExString` behalten ihren Stil; clang-tidy lässt
  beide aus, codespell Haikus Code, Compiler-Warnungen keinen.

## Presets

| Preset | Für |
| --- | --- |
| `dev` | tägliche Arbeit: Debug, statisch, Unit- und Funktionstests |
| `ci` | Release, Warnungen als Fehler, als Workflow: `cmake --workflow --preset ci` |
| `package` | das Programm, wie es ausgeliefert wird: Release, gestrippt, ohne Tests |
| `shared` | gemeinsame Bibliotheken: Exporte und RPATH |
| `multi` | Debug und Release in einem Baum |
| `tidy` | clang-tidy auf jeder übersetzten Datei |
| `asan` | AddressSanitizer + UndefinedBehaviorSanitizer |
| `docs` | Coverage, Testbericht und API-Referenz für die Doku-Site |
| `fuzz` | Fuzz-Ziele als libFuzzer-Programme (nur Clang) |

```sh
git submodule update --init --recursive
export VCPKG_ROOT=~/vcpkg
cmake --workflow --preset ci
cmake --preset tidy && cmake --build --preset tidy
```

Ein Build-Verzeichnis aus der Zeit vor diesem Layout bricht das Konfigurieren
ab (`configure_file … Not a directory`); dann `build/` löschen.

## Code hinzufügen

- **Eine Quelle oder ein Header:** in der `CMakeLists.txt` des Pakets
  nennen; kein `file(GLOB)`. Ein Unit-Test bekommt seine Zeile
  `libbeezer_add_unit_test()` bzw. `beezer_add_unit_test()`, ein Fuzz-Ziel
  `libbeezer_add_fuzz_target()`.
- **Ein Archivierer:** Quellen in `libbeezer/libbeezer/archivers/`, als
  `private` Header, eine Fabrikfunktion in der Liste von `Archivers.cpp`; mit
  Fuzz-Ziel und Korpus.
- **Ein Paket:** nach der Checkliste am Ende des
  [CMake-Strukturleitfadens](cmake-project-structure-p1204r0-guide.md#checklist-for-a-new-package).

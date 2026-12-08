# HaikuKits

Haikus Storage Kit und die Teile des Support Kits, die Beezer braucht, für Linux. Die Bibliothek
`haiku_kits` (`haiku_kits::haiku_kits`) ist kein Nachbau: Sie besteht aus Haikus eigenem Code, so wie
Haiku ihn für seine Build-Werkzeuge unter Linux baut (`libroot_build`, `libbe_build`).

**Quelle:** [Haiku](https://github.com/haiku/haiku), Commit `b1d497bb69`, MIT-Lizenz ([License.md](License.md), Haikus Datei aus diesem Commit). Die
Verzeichnisse hier haben dieselben Pfade wie in Haikus Baum, sodass sich jede Datei gegen das
Original diffen lässt. Der erste Commit enthält die unveränderte Kopie.

| Hier | Aus Haiku | Inhalt |
|---|---|---|
| `src/build/libroot/` | `src/build/libroot/` | die Systemaufrufe (`_kern_*`) über POSIX, Attribute als xattr, Fehlercodes, Threads und Teams |
| `src/build/libbe/storage/` | `src/build/libbe/storage/` | `BEntry`, `BDirectory`, `BFile`, `BNode`, `BNodeInfo`, `BStatable`, `BVolume` |
| `src/kits/storage/` | `src/kits/storage/` | `BPath`, `BSymLink`, `BEntryList`, `find_directory()` für `BPath` |
| `src/kits/support/` | `src/kits/support/` | `BString`, `BStringList`, `BList`, `BDataIO`/`BPositionIO`, `BFlattenable` |
| `headers/` | `headers/` | die Header, die diese Dateien brauchen (`build/` vor `os/` und `private/`) |

## Umfang

Nur, was Beezer braucht. Nicht enthalten sind Node-Monitoring, Queries, die MIME-Datenbank,
`BAppFileInfo`, `BResources` und Disk-Devices. `BMessage`, `BBitmap`, `BMimeType`, `BLocker`,
`BMessenger`, `BLooper` und `BHandler` kommen von NewGUI (Namensraum `ngui`). Die Header der Kits
deklarieren deshalb keine dieser Klassen, auch nicht vorwärts: Beezers Code nutzt beide mit
`using namespace ngui`, und eine zweite globale Deklaration würde jeden Namen mehrdeutig machen.
Das prüft `libhaiku_kits/tests/CoexistenceTest.cpp`.

## Benutzen

`target_link_libraries(<ziel> PRIVATE haiku_kits::haiku_kits)` bringt alles mit, was Haikus Build für
seinen Host-Code setzt: `BeOSBuildCompatibility.h` wird vor jede Quelldatei gesetzt, dazu die
Plattform (`HAIKU_HOST_PLATFORM_LINUX`), Attribute als xattr (`HAIKU_HOST_USE_XATTR`) und
`-Wno-multichar` für Haikus Typcodes (`'PNG '`).

Wie in Haikus Host-Build sind `errno` und die `E*`-Konstanten Haikus Fehlercodes, sodass
`errno == ENOENT` und `strerror(B_ENTRY_NOT_FOUND)` so funktionieren, wie Beezer es von Haiku
kennt. Anders als dort leitet die Bibliothek bei ihren Nutzern `close()`, `dup2()` und die übrigen
Funktionen für Dateideskriptoren nicht auf Haikus Deskriptoren um
(`_HAIKU_BUILD_DONT_REMAP_FD_FUNCTIONS`): Diese Makros träfen auch Beezers Pipes zu den
Archivprogrammen und jede Methode gleichen Namens, etwa `std::ofstream::close()`.

## Abweichungen vom Original

Jede Abweichung ist im Code mit `Beezer:` kommentiert.

- **`find_directory()`** (`src/build/libroot/find_directory.cpp`): Haikus Host-Fassung legt alle
  Verzeichnisse unter das Ausgabeverzeichnis seines Builds. Diese Fassung bildet sie auf die
  XDG-Verzeichnisse ab: Einstellungen `$XDG_CONFIG_HOME` (sonst `~/.config`), Daten
  `$XDG_DATA_HOME`, Cache `$XDG_CACHE_HOME`, Schreibtisch aus `user-dirs.dirs` (dort lokalisiert,
  etwa `~/Schreibtisch`), Papierkorb `$XDG_DATA_HOME/Trash/files`, temporäre Dateien `$TMPDIR`
  (sonst `/tmp`).
- **Threads und Teams** (`src/build/libroot/thread.cpp`): Haikus Host-Fassung hat hier nur
  Attrappen, Beezer startet aber Threads für seine Archivierer und die Archivprogramme als
  Prozesse. `spawn_thread()` legt einen `std::thread` an, der wie bei Haiku angehalten startet:
  Er läuft mit `resume_thread()` los oder mit `wait_for_thread()`, das auch sein Ergebnis
  liefert. Ein laufender Thread lässt sich von außen weder anhalten noch beenden
  (`suspend_thread()` und `kill_thread()` geben `B_NOT_ALLOWED`). Teams sind Prozesse, ihre ID
  ist die Prozess-ID (Threads haben IDs ab 2^30, über jeder Linux-PID). Für sie gehen
  `wait_for_thread()` (Exit-Status, `B_INTERRUPTED` nach einem Signal), `resume_thread()`/
  `suspend_thread()` (`SIGCONT`/`SIGSTOP`), `kill_thread()`, `kill_team()` und `send_signal()`,
  das `OS.h` nun deklariert (bei Haiku steht es in `<signal.h>`). `get_system_info()` liefert
  Speicher und Prozessoren. Die Semaphoren (`sem.cpp`) bleiben Haikus Attrappen für ein
  einziges Thread; Beezer braucht keine.
- **Icons:** `BNodeInfo` hat kein `GetIcon()`, `SetIcon()` und `GetTrackerIcon()` mehr, `Mime.h`
  kein `get_device_icon()` für ein `BBitmap`. Icons kommen von NewGUIs `BIconUtils`.
- **Header ohne Interface/App Kit:** `Path.h` und `NodeInfo.h` binden `Message.h` nicht mehr ein,
  sondern nur `TypeConstants.h`, das sie davon brauchten. `Mime.h` bindet `MimeType.h` nicht mehr
  ein, `app_verb` steht nun dort. `NodeMonitor.h` deklariert `watch_node()` und die anderen
  Funktionen mit `BMessenger` nicht mehr.
- **`min_c`/`max_c`** (`SupportDefs.h`) sind so gesetzt wie in NewGUIs `SupportDefs.h`, damit
  beide Header in beliebiger Reihenfolge ohne Warnung eingebunden werden können.
- **`errno` pro Thread** (`errors.cpp`): Der Zwischenspeicher der Fehlerabbildung ist
  `thread_local`. Haikus Build-Werkzeuge haben einen Thread, Beezers Archivierer laufen in eigenen.
- **Geteilte Tabellen mit Sperre:** Aus demselben Grund sind die Tabelle der Deskriptoren
  (`fs_descriptors.cpp`) und der Pfad-Cache der Verzeichnisse (`fs.cpp`) mit einem Mutex
  geschützt, und die Fehlerabbildung (`errors.cpp`) wird mit `std::call_once` gefüllt. Zwei
  Fenster, die zugleich Archive öffnen, haben die Deskriptor-Tabelle sonst beschädigt.
- **Fehlerkorrekturen:** Die `*at()`-Funktionen in `fs.cpp` reichen für einen Deskriptor ohne
  Pfad nicht mehr `NULL` an `fstatat()`, `fchmodat()`, `fchownat()` und `utimensat()` weiter
  (unter glibc nicht erlaubt), sondern rufen `fstat()`, `fchmod()`, `fchown()` und `futimens()`.
  `snooze()` (`misc.cpp`) prüfte das Ergebnis von `sleep()` auf `< 0`, das ist unsigned;
  `BVolume::SetTo()` prüfte `dev_t` auf `>= 0`, das unter Linux unsigned ist.
  Das Attributverzeichnis eines Pfads (`fs_attr_untyped.cpp`) öffnet die Datei in einem Schritt
  mit `O_NOFOLLOW` (`ELOOP` heißt: ein Symlink, dessen Pfad es behält) statt erst mit `lstat()`
  zu prüfen und dann mit `open()` zu öffnen: Dazwischen konnte die Datei durch einen Symlink
  ersetzt werden, dem `open()` gefolgt wäre.
- **Warnungen:** Die Bibliothek baut mit `-Wall -Wextra -Wpedantic` ohne Warnungen, mit GCC und mit Clang.
  Dafür sind die Namen unbenutzter Parameter auskommentiert (`/*name*/`), der Kopierkonstruktor
  von `BDirectory` initialisiert `BNode` ausdrücklich, der von `BList` auch `fResizeThreshold`,
  das `operator=()` liest (GCC 14 warnt bei `-O3`), die für die Binärkompatibilität
  reservierten Felder der Header (`_reserved`, `_reservedData`, `fSecretEntry`) sind
  `[[maybe_unused]]`, und der Puffer in `BString::SetToFormatVarArgs()` hat eine konstante Größe
  statt eines Arrays variabler Länge. `BString` kopiert Zeichenketten mit `copy_up_to()` statt
  `strncpy()`, das dasselbe tut: GCC warnt im optimierten Build (`-Wstringop-truncation`), wenn
  `strncpy()` genau die Länge der Zeichenkette kopiert und die Null nicht mitnimmt. Die setzt
  `BString` selbst. `String.cpp` hat die beiden Symbole für alte Haiku-Programme
  nicht mehr (`__ls__7BStringR7BString`, `_ZN7BStringixEi`): Sie gaben C++-Typen mit C-Linkage
  zurück, und Beezers statische Bibliothek hat keine solchen Programme zu bedienen.
  `BeOSBuildCompatibility.h` schreibt die variadischen Makros für `open()`, `openat()` und
  `fcntl()` mit `__VA_ARGS__` statt mit GNUs benannten Parametern (`openMode...`).

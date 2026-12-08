# Beezer

[![Build](https://github.com/dirkjink/Beezer/actions/workflows/build.yml/badge.svg?branch=master)](https://github.com/dirkjink/Beezer/actions/workflows/build.yml)
[![CodeQL](https://github.com/dirkjink/Beezer/actions/workflows/codeql.yml/badge.svg?branch=master)](https://github.com/dirkjink/Beezer/actions/workflows/codeql.yml)
[![OpenSSF Scorecard](https://api.scorecard.dev/projects/github.com/dirkjink/Beezer/badge)](https://scorecard.dev/viewer/?uri=github.com/dirkjink/Beezer)
[![Coverage](https://dirkjink.github.io/Beezer/coverage/badge.svg)](https://dirkjink.github.io/Beezer/coverage/)
[![Docs](https://github.com/dirkjink/Beezer/actions/workflows/docs.yml/badge.svg?branch=master)](https://dirkjink.github.io/Beezer/)
Beezer is an archive manager that can extract and browse, create and add to archive files and also split and rejoin them. 
It extracts 7zip, bzip2, gzip, lha, rar, tar, xz and zip files and creates 7zip, bzip2, gzip, tar and zip archives.

![Beezer](Beezer.png)

## Port auf NewGUI

Beezer wird von Haiku auf [NewGUI](https://github.com/dirkjink/NewGUI) portiert, ein
plattformübergreifendes UI-Toolkit nach dem Vorbild von Haikus Interface Kit, zunächst für Linux.
Der Haiku-Build ist entfernt, ebenso was nur er brauchte: Beezers alte `ColumnListView` (jetzt
NewGUIs `BColumnListView`), `SplitPane` (`BSplitView`), `URLView`, der `JoinerStub` und die
Ressourcendatei `Beezer.rdef`, das Tracker-Add-on (jetzt `beezer --create`); Haikus Fassung bleibt
in der Git-Historie.

| Teil | Inhalt |
|---|---|
| `external/NewGUI` | das Toolkit, als git-Submodule |
| [`Source/HaikuKits`](Source/HaikuKits/README.md) | Haikus Storage Kit und `BString`/`BList`, wie Haiku sie unter Linux baut, dazu Threads und Teams |
| `Source/BeezerCore.cmake` | der Kern ohne Fenster (`beezer_core`): `Archiver`, `PipeMgr`, Listen und die Archivierer für 7z, bzip2, gzip, lha, rar, tar, xz und zip, fest eingebunden statt als Add-ons |
| `Source/BeezerApp.cmake` | die Fenster (`beezer_ui`) und das Programm `beezer`: Anwendung, Start-, About- und Hauptfenster mit Archivliste (NewGUIs `BColumnListView`), Werkzeug- und Infoleiste, Log, Fortschritts- und Statusfenster |
| `data/icons/beezer` | Beezers Icons als SVG, aus den Icon-O-Matic-Dateien in `Icons/` konvertiert ([README](data/icons/beezer/README.md)) |
| `data/images` | die Bilder, die in Haikus Fassung als PNG-Ressourcen in `Beezer.rdef` lagen |
| `tests/snapshots` | Referenzbilder der Fenster (NewGUIs Test-Kit, headless mit Skia); `--update-snapshots` erneuert sie |

Das Hauptfenster öffnet,
listet, entpackt (alles oder die Auswahl), testet, löscht aus Archiven und fügt hinzu, mit den
Rückfragen von Haikus Fassung; Dateien öffnet es mit `xdg-open`, den Papierkorb erreicht es über
`gio trash`. Einträge lassen sich in den Dateimanager ziehen (Beezer entpackt sie dafür vorher in
ein temporäres Verzeichnis), auf die Liste abgelegte Dateien kommen in den Ordner der Zeile.
Neue Archive legt Beezer über den Speichern-Dialog des Systems an; den Typ bestimmt die Endung des
Namens (ohne bekannte Endung der Standardtyp), danach wählt der Hinzufügen-Dialog die Dateien.
Kommentare (beim Öffnen gezeigt, wenn das Archiv einen hat), die Archivinfo und das Passwort
(für 7z und rar) gehen wie in Haikus Fassung; das Passwort-Feld im Hinzufügen-Dialog gibt es nicht,
der Dialog des Systems nimmt keine eigenen Views auf (das Passwort aus „Datei“ gilt auch dort).
Die Suche wählt Einträge nach Anfang, Ende, Teil, Platzhaltern oder regulärem Ausdruck in einer
Spalte aus (mit `RegExString` aus OpenTracker, wie Haikus Fassung).
Neue Ordner im Archiv legt Beezer im ausgewählten Ordner an.
Die Einstellungen haben ihre acht Seiten wie in Haikus Fassung, ohne das Registrieren der
Dateitypen (Haikus MIME-Datenbank gibt es unter Linux nicht).
Dateien teilen und zusammenfügen geht wie bei Haiku; das „selbst zusammenfügende Programm“ neben
den Teilen ist unter Linux ein Shell-Skript (`_Create_<Name>`), das sie mit `cat` zusammenfügt
(Haikus `JoinerStub` war ein Haiku-Programm mit Ressourcen).

QuickCreate, bei Haiku ein Tracker-Add-on, ist `beezer --create <Dateien>`: Es packt die
Dateien in ein Archiv in ihrem Ordner (Dateien aus mehreren Ordnern unter dem gemeinsamen Ordner);
ohne Dateien wartet das Fenster auf Dateien, die darauf abgelegt werden.

Das Programm liegt nach dem Bauen in `build/<preset>/beezer`, daneben seine Icons, Bilder und das
Handbuch (`docs`, das „Hilfe“ öffnet); es öffnet die Archive, die ihm auf der Kommandozeile genannt
werden. Installiert findet es sie in `share/beezer` neben seinem `bin` (siehe „Installieren“).
Die Archivierer rufen die Programme des Systems auf (`zip`/`unzip`/`zipnote`, `tar`, `gzip`,
`bzip2`, `xz`, `7za`, `lha`, `unrar`); ihre Tests überspringen ein Format, dessen Programme
fehlen. 7-Zip ist auf heutigen Distributionen 7-Zip 23 (statt p7zip), das seine Dateien nur mit
`-bb1` nennt und Zeiten mit dem heutigen Versatz zur UTC umrechnet; Beezer listet deshalb in UTC.
Das `lha` der Distributionen ist lhasa, das nur auflistet, testet und entpackt: Mit ihm bietet
Beezer lha nicht zum Anlegen an und kann nichts hinzufügen oder löschen. rar-Archive legt Beezer
nicht an (`unrar` entpackt nur); Haikus Fassung bot rar trotzdem an.

**Bauen** (CMake 3.27+, Ninja, GCC 13+ oder Clang 19+, [vcpkg](https://github.com/microsoft/vcpkg) mit `VCPKG_ROOT`):

```sh
git submodule update --init
cmake --preset debug
cmake --build --preset debug
ctest --preset debug
```

`cmake --workflow --preset ci` baut und testet in einem Schritt, mit Warnungen als Fehler;
das Preset `asan` baut mit AddressSanitizer und UBSan (`cmake --preset asan`,
`cmake --build --preset asan`, `ctest --preset asan`). Das Preset `package` baut das Programm,
wie es ausgeliefert wird (Release, gestrippt, ohne Tests: `-DBEEZER_STRIP=ON` linkt es ohne Symbole
und Debug-Informationen). Die CI baut es mit Warnungen als Fehler
(`-DBEEZER_WARNINGS_AS_ERRORS=ON`): GCC warnt über manchen Code erst mit `-O3`, `ci` baut mit `-O2`.

**Installieren:** `cmake --install` legt Beezer ab, wie eine Distribution es tut: das Programm in
`bin`, was es lädt in `share/beezer`, dazu die `.desktop`-Datei (Menüeintrag, „Öffnen mit“ für
die Archivtypen, Aktion „Archiv erstellen“), die AppStream-Metadaten, das Icon und die Lizenzen in
`share/doc/beezer/licenses` ([data/desktop](data/desktop/README.md)). Das Programm findet seine
Dateien von `bin` aus, die Installation funktioniert also unter jedem Präfix:

```sh
cmake --preset package
cmake --build --preset package
cmake --install build/package --prefix ~/.local   # oder: sudo cmake --install build/package
```

Der Präfix ist ohne `--prefix` `/usr/local`. Das Release-Archiv des Programms ist genau diese
Installation; entpackt läuft es aus seinem Ordner (`bin/beezer`) oder wird nach `~/.local` bzw.
`/usr/local` kopiert.

**CI:** Der Workflow `Build` baut und testet jede Änderung mit GCC 13 und 14 und Clang 19 und 20
(Preset `ci`), dazu mit den Sanitizern, und prüft, dass zwei Builds an verschiedenen Pfaden
byte-gleich sind. Er erzeugt eine SBOM von allem, was ausgeliefert wird, und prüft sie gegen
[OSV](https://osv.dev/) (Ausnahmen begründet in `osv-scanner.toml`). CodeQL analysiert den Code
und die Workflows, OpenSSF Scorecard die Aufstellung des Repositorys. Mehr in
[SECURITY.md](SECURITY.md).

**Doku-Site:** [dirkjink.github.io/Beezer](https://dirkjink.github.io/Beezer/) mit dem
Test-Nachweis (jeder Test mit Ergebnis und Begründung, siehe [tests/README.md](tests/README.md)),
dem Coverage-Bericht, der Code-Referenz (Doxygen) und Haikus Handbuch. Der Workflow `Docs` baut
sie mit `cmake --workflow --preset docs` (Coverage, Testlauf mit JUnit-Ausgabe, Code-Referenz)
aus jedem Commit auf `master`.

### Release

1. **Versions-Commit** (per PR): die Version in `CMakeLists.txt` (`project(... VERSION x.y.z)`) und
   in `vcpkg.json` (`version-semver`) setzen; das Fenster „Über Beezer“ zeigt die aus
   `CMakeLists.txt`. Der Release-Workflow bricht ab, wenn beide nicht zur Version des Tags passen
   (ein Pre-Release-Tag `vX.Y.Z-rc.N` gibt `X.Y.Z` frei).
2. **Release** auf GitHub mit dem Tag `vX.Y.Z` auf dem gemergten Commit in `master`
   veröffentlichen. Der Workflow `release.yml` baut aus dem Tag und hängt an das Release:
   - `beezer-X.Y.Z.tar.gz`: die Quellen mit NewGUI,
   - `beezer-X.Y.Z-linux-x86_64.tar.gz`: das Programm (Preset `package`, GCC 13), gestrippt
     und installiert (`bin/`, `share/`: Icons, Bilder, Handbuch, `.desktop`-Datei, AppStream und die
     Lizenzen von allem, was darin steckt),
   - `beezer-X.Y.Z.spdx.json`: die SBOM,
   - `beezer-X.Y.Z.intoto.jsonl`: die mit Sigstore signierte SLSA-Provenance.
3. **Reproduzierbarkeit:** Alle Zeitstempel kommen aus dem getaggten Commit (`SOURCE_DATE_EPOCH`),
   ein von Hand gepflegter Zeitstempel ist nicht nötig. Das Programm wird zweimal an verschiedenen
   Pfaden gebaut und verglichen, bevor es gepackt wird. Jede Kopie lässt sich nachbauen und
   gegen das Release-Asset prüfen (aus einem Checkout des Tags mit Submodul, mit GCC 13):

   ```sh
   .github/scripts/release-assets.sh X.Y.Z /tmp/assets && sha256sum /tmp/assets/*
   gh release download vX.Y.Z --pattern '*.tar.gz' --dir /tmp/release && sha256sum /tmp/release/*
   ```

4. **Herkunft prüfen** mit [slsa-verifier](https://github.com/slsa-framework/slsa-verifier):

   ```sh
   slsa-verifier verify-artifact beezer-X.Y.Z-linux-x86_64.tar.gz \
   	--provenance-path beezer-X.Y.Z.intoto.jsonl \
   	--source-uri github.com/dirkjink/Beezer --source-tag vX.Y.Z
   ```

### Was der Port in NewGUI findet

Beezer ist ein Probe-Port: Wo NewGUI einer Haiku-Anwendung etwas schuldig bleibt, kommt das hierher
und, wenn es entschieden ist, als PR nach NewGUI.

| Lücke | Stand |
|---|---|
| Das Test-Kit gibt es nur mit NewGUIs eigenen Tests | Option `NGUI_BUILD_TESTKIT` (heute `LIBNGUI_BUILD_TESTKIT`), [NewGUI#233](https://github.com/dirkjink/NewGUI/pull/233) |
| Keine Bilddateien laden (Haikus `BTranslationUtils::GetBitmap()`) | offen; Beezer liest PNGs vorerst selbst mit libpng (`ImageLoader`) |
| `BStringView` ohne eigene Textfarbe (Haikus `SetHighColor()`) | offen; Beezer hat eine eigene Überschrift-View |
| Kein `B_NOT_MINIMIZABLE` | offen; Beezers About-Fenster ist modal und braucht es nicht |
| Kinder, die eine View in `AttachedToWindow()` anlegt, wurden doppelt eingehängt (Assertion) | behoben in NewGUI ([NewGUI#235](https://github.com/dirkjink/NewGUI/pull/235)) |
| `BColumnListView` ohne Haikus `InitiateDrag()`/`MessageDropped()` | ergänzt, [NewGUI#245](https://github.com/dirkjink/NewGUI/pull/245) |
| Kein `B_NOT_V_RESIZABLE` | offen; Beezers Fortschrittsfenster lässt sich in der Höhe ändern |
| Kein `BScreen` | offen; neue Fenster nehmen Haikus Größe für große Bildschirme, `MoveOnScreen()` hält sie auf kleinen |
| `ViewRef::IsEnabled()` des Test-Kits kennt nur `BControl`s | offen; die Tests fragen Beezers `ImageButton` selbst |
| Keine App-ID für den Desktop (Waylands `app_id`, X11s `WM_CLASS`); SDL nahm den Programmnamen, und Beezer rief dafür SDL selbst auf | ergänzt, [NewGUI#296](https://github.com/dirkjink/NewGUI/pull/296): `BApplication::SetAppMetadata()`, auch für Benachrichtigungen (`desktop-entry`); Beezer bindet SDL nicht mehr selbst ein |
| Der Icon-Konverter las kein HVIF, das Format von Beezers Programm-Icon | ergänzt, [NewGUI#273](https://github.com/dirkjink/NewGUI/pull/273) |
| Einträge eines Untermenüs ließen sich unter X11 und Wayland nicht mit der Maus wählen: das Verlassen eines Menü-Popups galt als Position auf der Menüleiste | behoben in NewGUI ([NewGUI#276](https://github.com/dirkjink/NewGUI/pull/276)); Beezers Test wählt „Extract to“ über die Menüs mit den Ereignissen des Fenstersystems |
| Unter GNOME kam ein Drop aus Nautilus nicht in Beezer an (Beezer läuft dort als X11-Programm): Mutter schickt direkt nach `XdndDrop` ein `XdndLeave`, das den Drop abbrach | behoben in NewGUI ([NewGUI#294](https://github.com/dirkjink/NewGUI/pull/294)) mit einem X11-Test in Mutters Reihenfolge |
| Unter X11 stürzte Beezer beim Ziehen aus einem Fenster heraus ab (`BadWindow`): das eigene Zugbild unter dem Zeiger galt als Ziel und war im nächsten Moment geschlossen | behoben in NewGUI ([NewGUI#295](https://github.com/dirkjink/NewGUI/pull/295)): eigene Popups sind kein Ziel, ein verschwundenes Fenster beendet das Programm nicht mehr |
| `BFilePanel` nahm Filtermuster an, die SDLs Dialoge ablehnen (`*.zip`); der Dialog fiel still aus | behoben in Beezer (#25) und NewGUI ([NewGUI#292](https://github.com/dirkjink/NewGUI/pull/292)): `Show()` lehnt sie ab |

# Beezers Tests

GoogleTest, wie die Vorlage cmake-canonical es vorsieht (CONVENTION.md, Abschnitt 9): Ein
Unit-Test liegt als `<Name>.test.cpp` neben dem Code, den er prüft, und wird ein eigenes
Programm, benannt nach seinem Pfad (`libbeezer/libbeezer/Archiver.test.cpp` wird
`libbeezer.Archiver.test`). Was die Tests mehrerer Dateien brauchen, liegt in
`<Paket>/tests/`.

| Ort | Inhalt |
|---|---|
| `libhaiku_kits/tests/` | Haikus Storage und Support Kit unter Linux, und dass sie neben NewGUI bestehen (Haikus Stil, wie das Paket) |
| `libbeezer/libbeezer/*.test.cpp` | die Archivierer mit den Archivprogrammen des Systems; fehlt ein Programm, wird sein Format übersprungen; ihre Daten in `libbeezer/tests/data/` |
| `libbeezer/libbeezer/archivers/*.fuzz.cpp` | die Fuzz-Ziele, ihr Korpus in `libbeezer/fuzz/corpus/` (unten) |
| `beezer/beezer/*.test.cpp` | die Fenster und die Anwendung |
| `beezer/tests/installation/` | die Installation des Programms (`beezer-tests.installation`) |
| `beezer/tests/snapshots/` | die Referenzbilder der Fenster |

Die Fenster laufen headless mit NewGUIs Test-Kit (`ngui::testkit`): `Driver` bedient Anwendung
und Fenster, `EXPECT_IMAGE_SNAPSHOT` vergleicht ein gerendertes Fenster mit seiner Referenz in
`beezer/tests/snapshots/` (Look `be`, Backend Skia, Toleranz für Text). Neue oder geänderte
Referenzen entstehen mit `--update-snapshots` beim Aufruf eines Testprogramms (oder
`NGUI_UPDATE_SNAPSHOTS=1 ctest --preset <Preset>`); ein fehlgeschlagener Vergleich legt seinen
Bericht in `build/<Preset>/snapshot-report/`, in der CI als Artefakt `snapshot-report-<Job>`.

## Begründungsblock

Jeder Test beginnt, wie in NewGUI, mit drei Kommentaren in genau dieser Reihenfolge:
`What is tested:`, `Success criteria:`, `Why it matters:`. Ein Label darf über mehrere Zeilen
gehen, ein viertes gibt es nicht. Folgen Given/When/Then-Kommentare, steht davor eine Zeile, die
nur `//` enthält.

```cpp
TEST_F(AddOnWindowTest, CreatesAnArchiveOfTheFilesInTheirFolder)
{
	// What is tested: ...
	// Success criteria: ...
	// Why it matters: ...
	//
	// Given
	...
}
```

Aus den Blöcken und dem Testlauf erzeugt `.github/scripts/generate-test-catalog.py` die Seite
**Test-Nachweis** der Doku-Site; der Build-Workflow prüft die Form der Blöcke bei jedem PR
(`--check`). Die erzeugte Seite wird nicht eingecheckt.

## Fuzzing

Code, der Daten von außen verarbeitet, bekommt ein Fuzz-Ziel `<Name>.fuzz.cpp` neben dem Code mit
`BEEZER_FUZZ_TARGET(Name) { … }` aus `libbeezer/fuzz/FuzzTarget.hpp` (aus NewGUI übernommen),
eingetragen mit `libbeezer_add_fuzz_target()` in `libbeezer/CMakeLists.txt`. Der Rumpf
prüft seine Invarianten mit `BEEZER_FUZZ_CHECK` und trägt denselben Begründungsblock wie ein Test.
Bei Beezer sind das die Leser der Archivierer: Die Ausgabe der Archivprogramme (`unzip -v`,
`tar -tv`, `7za l`, `unrar v` …) trägt, was ein Archiv enthält, Namen, Größen, Daten, und ein
Archiv kann von überall kommen. Ein Ziel läuft auf zwei Arten:

- **Regression, in jedem Testlauf** und mit jedem Compiler als Test mit dem Namen des Ziels
  (`libbeezer.archivers.ZipArchiver.fuzz`): die leere Eingabe und alle Dateien in
  `libbeezer/fuzz/corpus/<Ziel>/`. Andere Eingaben, etwa die Funde eines Laufs, nimmt das
  Programm als Argumente (Dateien oder Verzeichnisse).
- **Fuzzing, nachts** im Workflow `fuzz.yml`: libFuzzer mit AddressSanitizer und
  UndefinedBehaviorSanitizer (Preset `fuzz`, nur Clang, `CC=clang CXX=clang++`), je Ziel ein
  eigener Job; PRs, die die Ziele oder die Leser ändern, fuzzen eine Minute je Ziel. Lokal:
  `cmake --preset fuzz && cmake --build --preset fuzz`, dann
  `build/fuzz/libbeezer/<Ziel> <Arbeitsverzeichnis> libbeezer/fuzz/corpus/<Ziel>`.

Ein Fund (Artefakt `fuzz-finding-<Ziel>`) kommt nach `libbeezer/fuzz/corpus/<Ziel>/` und ist damit
dauerhaft eine Regressionseingabe. Danach wird der Code korrigiert. Das erste Byte einer Eingabe
wählt den Leser (Auflisten, Entpacken, Testen, Hinzufügen, Löschen, Fehlerausgabe), der Rest ist
die Ausgabe des Programms. Der Korpus beginnt mit echten Ausgaben der Programme, die hier
installiert waren (zip, tar, gzip, xz), und den Eingaben zu jedem behobenen Fehler.

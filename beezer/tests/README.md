# Beezers Tests

GoogleTest, die Fenster headless mit NewGUIs Test-Kit (`ngui::testkit`): `Driver` bedient
Anwendung und Fenster, `EXPECT_IMAGE_SNAPSHOT` vergleicht ein gerendertes Fenster mit seiner
Referenz in `tests/snapshots/` (Look `be`, Backend Skia, Toleranz für Text). Neue oder geänderte
Referenzen entstehen mit `--update-snapshots` beim Aufruf von `beezer_tests` (oder
`NGUI_UPDATE_SNAPSHOTS=1 ctest --preset <Preset>`); ein fehlgeschlagener Vergleich legt seinen
Bericht in `build/<Preset>/snapshot-report/`, in der CI als Artefakt `snapshot-report-<Job>`.

| Ordner | Inhalt |
|---|---|
| `HaikuKits/` | Haikus Storage und Support Kit unter Linux, und dass sie neben NewGUI bestehen |
| `Core/` | die Archivierer mit den Archivprogrammen des Systems; fehlt ein Programm, wird sein Format übersprungen |
| `Ui/` | die Fenster, die Anwendung und ihre Installation |
| `fuzz/` | die Fuzz-Ziele und ihr Korpus (unten) |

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

Code, der Daten von außen verarbeitet, bekommt ein Fuzz-Ziel `tests/fuzz/<Name>Fuzz.cpp` mit
`BEEZER_FUZZ_TARGET(Name) { … }` aus `tests/fuzz/FuzzTarget.h` (aus NewGUI übernommen). Der Rumpf
prüft seine Invarianten mit `BEEZER_FUZZ_CHECK` und trägt denselben Begründungsblock wie ein Test.
Bei Beezer sind das die Leser der Archivierer: Die Ausgabe der Archivprogramme (`unzip -v`,
`tar -tv`, `7za l`, `unrar v` …) trägt, was ein Archiv enthält, Namen, Größen, Daten, und ein
Archiv kann von überall kommen. Ein Ziel läuft auf zwei Arten:

- **Regression, in jedem Testlauf** und mit jedem Compiler als Test `FuzzRegressionTest.<Name>`:
  die leere Eingabe und alle Dateien in `tests/fuzz/corpus/<Name>/`. Die Umgebungsvariable
  `BEEZER_FUZZ_CORPUS_DIR` lässt einen anderen Korpus laufen, etwa die Funde eines Laufs.
- **Fuzzing, nachts** im Workflow `fuzz.yml`: libFuzzer mit AddressSanitizer und
  UndefinedBehaviorSanitizer (Preset `fuzz`, nur Clang, `CC=clang CXX=clang++`), je Ziel ein
  eigener Job; PRs, die die Ziele oder die Leser ändern, fuzzen eine Minute je Ziel. Lokal:
  `cmake --preset fuzz && cmake --build --preset fuzz`, dann
  `build/fuzz/tests/beezer_fuzz_<Name> <Arbeitsverzeichnis>`.

Ein Fund (Artefakt `fuzz-finding-<Name>`) kommt nach `tests/fuzz/corpus/<Name>/` und ist damit
dauerhaft eine Regressionseingabe. Danach wird der Code korrigiert. Das erste Byte einer Eingabe
wählt den Leser (Auflisten, Entpacken, Testen, Hinzufügen, Löschen, Fehlerausgabe), der Rest ist
die Ausgabe des Programms. Der Korpus beginnt mit echten Ausgaben der Programme, die hier
installiert waren (zip, tar, gzip, xz), und den Eingaben zu jedem behobenen Fehler.

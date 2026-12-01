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
| `Ui/` | die Fenster und die Anwendung |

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

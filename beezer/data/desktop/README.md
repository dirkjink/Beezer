# Beezer auf dem Desktop

Was `cmake --install` für den Linux-Desktop ablegt ([beezer/cmake/BeezerInstall.cmake](../../cmake/BeezerInstall.cmake)).
Die Dateien laufen alle unter der App-ID `io.github.dirkjink.Beezer` (in CMake `BEEZER_APP_ID`).
Dieselbe ID gibt Beezer mit NewGUIs `BApplication::SetAppMetadata()` auch seinen Fenstern, als
`app_id` unter Wayland und als `WM_CLASS` unter X11, und seinen Benachrichtigungen (`desktop-entry`).
So bringt der Desktop Fenster, Menüeintrag und Icon zusammen.

| Datei | Installiert nach | Inhalt |
|---|---|---|
| `io.github.dirkjink.Beezer.desktop` | `share/applications/` | Menüeintrag, die Archivtypen, die Beezer öffnet („Öffnen mit“), und die Aktion „Archiv erstellen“ (`beezer --create`, QuickCreate) |
| `io.github.dirkjink.Beezer.metainfo.xml.in` | `share/metainfo/io.github.dirkjink.Beezer.metainfo.xml` | AppStream-Metadaten für Softwarecenter; CMake setzt die Version und den Tag der Quellen ein (`SOURCE_DATE_EPOCH`, bei einem Release der des Release-Commits) |
| `io.github.dirkjink.Beezer.svg` | `share/icons/hicolor/scalable/apps/` | das Programm-Icon |
| `Beezer.hvif` | – | die Quelle des Icons |

Die Archivtypen der `.desktop`-Datei tragen die Namen aus shared-mime-info: zip, tar,
tar mit gzip, bzip2 oder xz, gzip, bzip2, xz, 7z, lha und rar. Für lha und rar bietet Beezer
mit den Programmen heutiger Distributionen nur Öffnen und Entpacken an.

## Das Icon

Haikus Fassung hatte ihr Icon als HVIF in der Ressourcendatei. Es war der `vector_icon` in
`Source/Beezer/Beezer.rdef`, die mit dem Haiku-Build entfernt wurde (Commit `417c3ac`).
`Beezer.hvif` enthält genau diese Bytes:

```sh
git show 417c3ac^:Source/Beezer/Beezer.rdef | sed -n '/^resource vector_icon {/,/^};/p' \
	| grep -o '\$"[0-9A-F]*"' | tr -d '$"\n' | xxd -r -p > data/desktop/Beezer.hvif
```

Das SVG erzeugt NewGUIs Icon-Konverter, der HVIF seit [NewGUI#273](https://github.com/dirkjink/NewGUI/pull/273)
liest. Er braucht `numpy` und `shapely`, wie bei [Beezers übrigen Icons](../icons/beezer/README.md).
Das SVG wird nicht von Hand bearbeitet.

```sh
python3 external/NewGUI/libngui/data/icons/haiku/tools/iom2svg.py data/desktop/Beezer.hvif \
	data/desktop/io.github.dirkjink.Beezer.svg
```

Das Icon steht unter BSD-3-Clause wie Beezer, die Metadaten unter CC0-1.0 (`metadata_license`).

## Prüfen

```sh
desktop-file-validate data/desktop/io.github.dirkjink.Beezer.desktop
appstreamcli validate --no-net build/<preset>/io.github.dirkjink.Beezer.metainfo.xml
```

Der Test `Installation.GivesTheDesktopValidFilesUnderOneId` installiert Beezer und prüft die
installierten Dateien mit beiden Programmen. In der CI sind sie installiert, lokal überspringt
der Test die Prüfung ohne sie (Pakete `desktop-file-utils` und `appstream`).

Neue `.desktop`-Dateien in `share/applications` lesen die Desktops meist von selbst. Für
„Öffnen mit“ hilft sonst `update-desktop-database ~/.local/share/applications`.

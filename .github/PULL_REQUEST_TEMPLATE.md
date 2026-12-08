## Was

<!-- Was ändert dieser PR? -->

## Warum

<!-- Warum ist die Änderung nötig? Issue verlinken, falls vorhanden: Fixes #... -->

## Checkliste

- [ ] `cmake --workflow --preset ci` läuft lokal durch (Bauen und Tests, Warnungen als Fehler)
- [ ] `cmake --preset asan`, `cmake --build --preset asan` und `ctest --preset asan` laufen durch
- [ ] `cmake --preset tidy && cmake --build --preset tidy` ist ohne Befund, `codespell` ebenso
- [ ] Verhaltensänderungen sind durch Tests abgedeckt, geänderte Fenster durch Referenzbilder
- [ ] Dokumentation (README, `CONVENTION.md`, `docs/`) ist angepasst, wo nötig
- [ ] Kommentare: Für jede Regel, die der PR einführt oder verschiebt: **Wo steht sie schon?**
      (eine maßgebliche Stelle, sonst ein Satz mit Verweis); für jeden Verweis auf
      `CONVENTION.md` oder `docs/`: **Habe ich den Abschnitt geöffnet?**
- [ ] Änderungen an `libhaiku_kits` sind mit `Beezer:` markiert und in dessen README aufgeführt
- [ ] Lücken in NewGUI sind in der Tabelle „Was der Port in NewGUI findet“ eingetragen

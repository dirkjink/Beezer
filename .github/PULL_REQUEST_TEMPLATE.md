## Was

<!-- Was ändert dieser PR? -->

## Warum

<!-- Warum ist die Änderung nötig? Issue verlinken, falls vorhanden: Fixes #... -->

## Checkliste

- [ ] `cmake --workflow --preset ci` läuft lokal durch (Bauen und Tests, Warnungen als Fehler)
- [ ] `cmake --build --preset asan` und `ctest --preset asan` laufen durch
- [ ] Verhaltensänderungen sind durch Tests abgedeckt, geänderte Fenster durch Referenzbilder
- [ ] README ist angepasst, wo nötig
- [ ] Änderungen an `Source/HaikuKits` sind mit `Beezer:` markiert und in dessen README aufgeführt
- [ ] Lücken in NewGUI sind in der Tabelle „Was der Port in NewGUI findet“ eingetragen

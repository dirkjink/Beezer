# Beezer

![Coverage](https://dirkjink.github.io/Beezer/coverage/badge.svg)

Beezer ist ein Archivprogramm: Es entpackt und durchsucht Archive, legt neue an, fügt Dateien
hinzu und teilt Dateien in Stücke und fügt sie wieder zusammen. Es liest 7-Zip, bzip2, gzip, lha,
rar, tar, xz und zip und legt 7-Zip-, bzip2-, gzip-, tar- und zip-Archive an.

Beezer stammt aus Haiku und wird auf [NewGUI](https://github.com/dirkjink/NewGUI) portiert, ein
plattformübergreifendes UI-Toolkit nach dem Vorbild von Haikus Interface Kit, zunächst für Linux.
Wie der Port aufgebaut ist und wie man Beezer baut, steht in
[Beezer und der Port](../README.md).

## Auf dieser Seite

- **Projektdokumente:** die README-Dateien des Repositorys, die
  [Konventionen](../CONVENTION.md) und die [Sicherheitsrichtlinie](../SECURITY.md).
- **Projektstruktur:** Beezers Aufbau folgt der Vorlage
  [cmake-canonical](https://github.com/dirkjink/cmake-canonical): Pakete im Layout von P1204R0
  (`libhaiku_kits`, `libbeezer`, `beezer`), Presets, Werkzeuge, Abhängigkeiten und Releases. Diese
  Seiten kommen von dort und sind englisch.
- **Test-Nachweis:** jeder Test des letzten Laufs mit seinem Ergebnis und seiner Begründung: was
  er prüft, woran Erfolg gemessen wird und warum es wichtig ist.
- **Handbuch (Haikus Fassung):** Beezers Handbuch, wie es mit Haikus Fassung kam. Die Fenster des
  Ports folgen ihm; wo der Port abweicht, steht es in [Beezer und der Port](../README.md).
- **Coverage-Bericht:** welche Zeilen von Beezers Code (mit Haikus Kits) die Tests ausführen.
- **API-Referenz:** die Bibliothek `libbeezer` mit Doxygen, aus ihren öffentlichen Headern.

Alles auf dieser Seite entsteht im Docs-Workflow aus dem Commit, der veröffentlicht wird.

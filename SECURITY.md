# Sicherheitsrichtlinie

## Unterstützte Versionen

Beezer wird gerade von Haiku auf NewGUI portiert, eine Freigabe des Ports gibt es noch nicht.
Sicherheitskorrekturen fließen in `master` ein. Ab der ersten Freigabe erhält nur die jeweils
neueste Version Korrekturen.

## Eine Schwachstelle melden

Schwachstellen bitte **nicht** als öffentliches Issue melden, sondern vertraulich über
[GitHub Security Advisories](https://github.com/dirkjink/Beezer/security/advisories/new).

Hilfreich sind:

- eine Beschreibung der Schwachstelle und ihrer Auswirkung
- die betroffene Version bzw. der Commit
- Schritte zur Reproduktion, wenn möglich mit einem Archiv, das den Fehler auslöst

Eine Eingangsbestätigung kommt innerhalb weniger Tage. Bitte vor einer Veröffentlichung
angemessen Zeit für eine Korrektur lassen. Fehler, die im Toolkit liegen, gehören zu
[NewGUI](https://github.com/dirkjink/NewGUI/security/advisories/new).

## Hinweise zum Umfang

Beezer öffnet Archive, die von irgendwoher stammen. Es entpackt sie nicht selbst, sondern ruft
die Archivprogramme des Systems auf (`zip`/`unzip`, `tar`, `7za`, `unrar`, `lha` ...) und liest
deren Ausgabe. Ausdrücklich willkommen sind Meldungen über:

- **Speicherfehler** (Überläufe, Use-after-free, undefiniertes Verhalten) beim Lesen dieser
  Ausgabe, also bei Dateinamen, Größen, Daten und Kommentaren aus einem Archiv,
- **Befehle oder Pfade, die ein Archiv unterschieben kann**, etwa über Dateinamen, die als
  Optionen eines Archivprogramms gelesen werden, oder beim Entpacken außerhalb des Zielordners,
- das **selbst zusammenfügende Skript** (`_Create_<Name>`), das der Dateiteiler neben die Teile
  legt.

Schwachstellen der Archivprogramme selbst gehören zu deren Projekten.

Bereits umgesetzte Maßnahmen:

- **Keine Shell zwischen Beezer und den Archivprogrammen.** Beezer startet sie mit
  `posix_spawnp()` und einer Liste von Argumenten. Ein Dateiname wird nie von einer Shell gelesen.
- **Der Code wird statisch analysiert.** Der Workflow CodeQL untersucht Beezer (C++, mit NewGUI
  und dem Code aus Haiku, so wie er ins Programm gelinkt wird) und die Workflow-Definitionen bei
  jeder Änderung und wöchentlich. Die Ergebnisse stehen unter Security → Code scanning.
- **Abhängigkeiten werden laufend geprüft.** Der Build-Workflow erzeugt eine SBOM (SPDX 2.3) von
  allem, was Beezer ausliefert: die vcpkg-Abhängigkeiten, NewGUI (mit dem Commit des Submoduls)
  und der Code aus Haiku und OpenTracker in Beezers Baum. Er schlägt fehl, wenn eine davon von
  einer in [OSV](https://osv.dev/) bekannten Schwachstelle betroffen ist, bei jeder Änderung und
  wöchentlich. Ausnahmen stehen begründet und befristet in `osv-scanner.toml`. Die SBOM liegt
  jedem Lauf als Artefakt bei. Dependabot schlägt Aktualisierungen der vcpkg-Baseline, des
  NewGUI-Submoduls, der per SHA gepinnten Actions und der per Hash gepinnten Python-Werkzeuge vor
  (`docs/VCPKG.md`, „SBOM and vulnerability scan“).
- **Die Leser der Archivierer werden gefuzzt.** Jedes Format hat ein libFuzzer-Ziel, das
  beliebige Bytes als Ausgabe des Archivprogramms in alle seine Leser gibt und den Baum des
  Archivfensters daraus baut (`libbeezer/libbeezer/archivers/*.fuzz.cpp`,
  `CONVENTION.md`, Abschnitt 9). Der Workflow Fuzz untersucht sie
  jede Nacht mit AddressSanitizer und UndefinedBehaviorSanitizer, jeder Testlauf spielt die
  eingecheckten Funde erneut ab.
- **Jede Änderung läuft durch AddressSanitizer und UndefinedBehaviorSanitizer.** Der
  Build-Workflow führt alle Tests auch im Preset `asan` aus, und clang-tidy prüft den Code im
  Preset `tidy`.
- **Der Build ist reproduzierbar.** Gleicher Commit und gleicher Compiler ergeben ein
  byte-identisches Programm, wo auch immer die Quellen liegen. Der Build-Workflow prüft das bei
  jeder Änderung.
- **Die Aufstellung des Repositorys wird öffentlich bewertet.** Das OpenSSF-Scorecard-Badge im
  README verweist auf die aktuelle Bewertung je Prüfung. Einige Prüfungen setzen mehrere
  Maintainer und Pflicht-Reviews voraus und fallen bei einem einzelnen Maintainer zwangsläufig
  niedrig aus (siehe den Kommentar zu `repo_token` in `.github/workflows/scorecard.yml`).
- **Release-Assets tragen eine SLSA-Provenance.** Der Release-Workflow baut Quellarchiv, Programm
  und SBOM aus dem Release-Tag, hängt sie an das GitHub-Release und ergänzt eine mit Sigstore
  signierte SLSA-Provenance (`*.intoto.jsonl`), prüfbar mit
  [slsa-verifier](https://github.com/slsa-framework/slsa-verifier). Die Assets sind
  reproduzierbar, die Provenance gilt also für jede nachgebaute Kopie (README, Abschnitt
  „Release“, und `docs/RELEASE.md`).

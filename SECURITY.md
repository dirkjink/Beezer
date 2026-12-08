# Security policy

## Supported versions

Beezer is being ported from Haiku to NewGUI; there is no release of the port yet. Security fixes
go into `master`. From the first release on, only the newest version receives fixes.

## Reporting a vulnerability

Please do **not** report vulnerabilities as public issues, but confidentially through
[GitHub Security Advisories](https://github.com/dirkjink/Beezer/security/advisories/new).

Helpful are:

- a description of the vulnerability and its impact
- the affected version or commit
- steps to reproduce, if possible with an archive that triggers the bug

You will get an acknowledgment within a few days. Please allow reasonable time for a fix before
publishing. Bugs in the toolkit belong to
[NewGUI](https://github.com/dirkjink/NewGUI/security/advisories/new).

## Scope

Beezer opens archives that come from anywhere. It does not unpack them itself but calls the
system's archive programs (`zip`/`unzip`, `tar`, `7za`, `unrar`, `lha` ...) and reads their
output. Reports are explicitly welcome about:

- **memory errors** (overflows, use-after-free, undefined behavior) while reading this output,
  that is, file names, sizes, dates and comments from an archive,
- **commands or paths an archive can slip in**, for example through file names read as options of
  an archive program, or when extracting outside the destination folder,
- the **self-joining script** (`_Create_<Name>`) that the file splitter puts next to the pieces.

Vulnerabilities of the archive programs themselves belong to their projects.

Measures already in place:

- **No shell between Beezer and the archive programs.** Beezer starts them with `posix_spawnp()`
  and a list of arguments. A file name is never read by a shell.
- **The code is analyzed statically.** The CodeQL workflow examines Beezer (C++, with NewGUI and
  the code from Haiku, as linked into the program) and the workflow definitions on every change
  and weekly. The results are under Security → Code scanning.
- **Dependencies are checked continuously.** The build workflow creates an SBOM (SPDX 2.3) of
  everything Beezer ships: the vcpkg dependencies, NewGUI (with the submodule's commit) and the
  code from Haiku and OpenTracker in Beezer's tree. It fails if one of them is affected by a
  vulnerability known to [OSV](https://osv.dev/), on every change and weekly. Exceptions are
  justified and time-limited in `osv-scanner.toml`. Every run keeps the SBOM as an artifact.
  Dependabot proposes updates of the vcpkg baseline, the NewGUI submodule, the SHA-pinned actions
  and the hash-pinned Python tools (`docs/VCPKG.md`, "SBOM and vulnerability scan").
- **The archivers' readers are fuzzed.** Each format has a libFuzzer target that feeds arbitrary
  bytes as the archive program's output into all of its readers and builds the archive window's
  tree from it (`libbeezer/libbeezer/archivers/*.fuzz.cpp`, `CONVENTION.md`, section 9). The Fuzz
  workflow examines them every night with AddressSanitizer and UndefinedBehaviorSanitizer; every
  test run replays the checked-in findings.
- **Every change runs through AddressSanitizer and UndefinedBehaviorSanitizer.** The build
  workflow also runs all tests in the preset `asan`, and clang-tidy checks the code in the preset
  `tidy`.
- **The build is reproducible.** The same commit and the same compiler give a byte-identical
  program, wherever the sources are. The build workflow checks this on every change.
- **The setup of the repository is rated publicly.** The OpenSSF Scorecard badge in the README
  links to the current rating per check. Some checks assume several maintainers and mandatory
  reviews and necessarily score low with a single maintainer (see the comment on `repo_token` in
  `.github/workflows/scorecard.yml`).
- **Release assets carry an SLSA provenance.** The release workflow builds the source archive,
  the program and the SBOM from the release tag, attaches them to the GitHub release and adds an
  SLSA provenance signed with Sigstore (`*.intoto.jsonl`), verifiable with
  [slsa-verifier](https://github.com/slsa-framework/slsa-verifier). The assets are reproducible,
  so the provenance applies to every rebuilt copy (README, section "Release", and
  `docs/RELEASE.md`).

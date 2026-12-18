# Beezer's tests

GoogleTest, as the template cmake-canonical provides (CONVENTION.md, section 9): a unit test is a
`<Name>.test.cpp` next to the code it checks and becomes a program of its own, named after its
path (`libbeezer/libbeezer/archiver.test.cpp` becomes `libbeezer.archiver.test`). What the tests
of several files need is in `<package>/tests/`.

| Location | Contents |
|---|---|
| `libhaiku_kits/tests/` | Haiku's Storage and Support Kits on Linux, and that they coexist with NewGUI (Haiku's style, like the package) |
| `libbeezer/libbeezer/*.test.cpp` | the archivers with the system's archive programs; if a program is missing, its format is skipped; their data in `libbeezer/tests/data/` |
| `libbeezer/libbeezer/archivers/*.fuzz.cpp` | the fuzz targets, their corpus in `libbeezer/fuzz/corpus/` (below) |
| `beezer/beezer/*.test.cpp` | the windows and the application |
| `beezer/tests/installation/` | the installation of the program (`beezer-tests.installation`) |
| `beezer/tests/snapshots/` | the reference images of the windows |

The windows run headless with NewGUI's test kit (`ngui::testkit`): `Driver` operates the
application and its windows, `LIBNGUI_EXPECT_IMAGE_SNAPSHOT` compares a rendered window with its reference
in `beezer/tests/snapshots/be/<scheme>/` (look `be` in the application's color scheme, light in the
tests, backend Skia, tolerance for text). New or changed
references are created with `--update-snapshots` when calling a test program (or
`NGUI_UPDATE_SNAPSHOTS=1 ctest --preset <preset>`); a failed comparison puts its report in
`build/<preset>/snapshot-report/`, in the CI as the artifact `snapshot-report-<job>`.

## Rationale block

As in NewGUI, every test opens with three comments in exactly this order: `What is tested:`,
`Success criteria:`, `Why it matters:`. A label may span several lines; there is no fourth one.
If Given/When/Then comments follow, a line containing only `//` comes before them.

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

From the blocks and the test run, `.github/scripts/generate-test-catalog.py` generates the page
**Test evidence** of the docs site; the build workflow checks the form of the blocks on every PR
(`--check`). The generated page is not checked in.

## Fuzzing

Code that processes outside data gets a fuzz target `<name>.fuzz.cpp` next to the code. It
defines libFuzzer's entry point `LLVMFuzzerTestOneInput()` and is registered with
`libbeezer_add_fuzz_target()` in `libbeezer/CMakeLists.txt`. The body checks its invariants with
`fuzz_check()` from `libbeezer/libbeezer/private/archiver_output.hpp` and carries the same
rationale block as a test.
In Beezer these are the archivers' readers: the output of the archive programs (`unzip -v`,
`tar -tv`, `7za l`, `unrar v` …) carries what an archive contains, names, sizes, dates, and an
archive can come from anywhere. A target runs in two ways:

- **Regression, in every test run** and with every compiler, as a test with the target's name
  (`libbeezer.archivers.zip_archiver.fuzz`): the empty input and all files in
  `libbeezer/fuzz/corpus/<target>/`. The program takes other inputs, such as the findings of a
  run, as arguments (files or directories).
- **Fuzzing, nightly** in the workflow `fuzz.yml`: libFuzzer with AddressSanitizer and
  UndefinedBehaviorSanitizer (preset `fuzz`, Clang only, `CC=clang CXX=clang++`), one job per
  target; PRs that change the targets or the readers fuzz one minute per target. Locally:
  `cmake --preset fuzz && cmake --build --preset fuzz`, then
  `build/fuzz/libbeezer/<target> <work directory> libbeezer/fuzz/corpus/<target>`.

A finding (artifact `fuzz-finding-<target>`) goes into `libbeezer/fuzz/corpus/<target>/` and so
becomes a permanent regression input. Then the code is fixed. The first byte of an input chooses
the reader (listing, extracting, testing, adding, deleting, error output), the rest is the
program's output. The corpus starts with real output of the programs that were installed here
(zip, tar, gzip, xz) and the inputs for every bug fixed.

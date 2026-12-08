## What

<!-- What does this PR change? -->

## Why

<!-- Why is the change needed? Link the issue, if there is one: Fixes #... -->

## Checklist

- [ ] `cmake --workflow --preset ci` passes locally (build and tests, warnings as errors)
- [ ] `cmake --preset asan`, `cmake --build --preset asan` and `ctest --preset asan` pass
- [ ] `cmake --preset tidy && cmake --build --preset tidy` has no findings, nor has `codespell`
- [ ] Changes in behavior are covered by tests, changed windows by reference images
- [ ] Documentation (README, `CONVENTION.md`, `docs/`) is updated where needed
- [ ] Comments: for every rule the PR introduces or moves: **Where is it already written?**
      (one authoritative place, otherwise a sentence with a reference); for every reference to
      `CONVENTION.md` or `docs/`: **Did I open the section?**
- [ ] Changes to `libhaiku_kits` are marked with `Beezer:` and listed in its README
- [ ] Gaps in NewGUI are entered in the table "What the port finds in NewGUI"

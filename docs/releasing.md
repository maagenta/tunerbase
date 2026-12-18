# Releasing

How TunerBase is numbered, and how to publish a version.

## The version number

The version is the one line in [`VERSION`](../VERSION), at the root of the repository:

- `0.2.0-dev`: version 0.2.0 is being worked on.
- `0.2.0`: version 0.2.0 is released.

The whole repository has one version. `tuner-cli` and the examples are part of it.

The numbers follow [Semantic Versioning](https://semver.org):

| change | from 1.0 on | until 1.0 |
|---|---|---|
| fixes only | patch: `1.2.0` → `1.2.1` | patch: `0.1.0` → `0.1.1` |
| something new | minor: `1.2.0` → `1.3.0` | minor: `0.1.0` → `0.2.0` |
| an incompatible change to the C API or its behaviour | major: `1.2.0` → `2.0.0` | minor: `0.1.0` → `0.2.0` |

## Where the number is

Some tools cannot read `VERSION`, so four files repeat the number, always **without `-dev`**:

| file | setting | used by |
|---|---|---|
| `src/tunerbase.h` | `TB_VERSION_MAJOR`, `TB_VERSION_MINOR`, `TB_VERSION_PATCH` | code that uses the library, and `tb_version()` |
| `library.json` | `"version"` | PlatformIO |
| `library.properties` | `version=` | Arduino |
| `idf_component.yml` | `version:` | ESP-IDF |

Nothing else needs editing: `CMakeLists.txt` reads `VERSION`, and `tb_version()` is built from the three macros.

## The check

```sh
scripts/check-versions.sh
```

| it checks | if not |
|---|---|
| `VERSION` is `X.Y.Z` or `X.Y.Z-dev` | error |
| the four files above say the same number | error |
| a released version has its heading with a date in `CHANGELOG.md` | error |
| a `-dev` heading in `CHANGELOG.md` has the number in `VERSION` | error |
| a released version has its tag, such as `v0.2.0` | warning: the tag is made after the first check |

It ends with status 1 if there is any error. It cannot tell whether the changelog is complete or well written: read it. It needs `sh`, so on Windows run it from Git Bash or WSL.

The `test_c_api` test also fails if `src/tunerbase.h` and `VERSION` differ.

## Publish a release

With version 0.2.0 as the example:

1. `VERSION`: change `0.2.0-dev` to `0.2.0`. The four copies already say `0.2.0`.
2. `CHANGELOG.md`: change `## 0.2.0-dev` to `## 0.2.0 — <today>`, as in `## 0.2.0 — 2027-01-31`.
3. Build, run the tests and run the check. Only the tag should be missing:

   ```sh
   cmake -B build && cmake --build build && ctest --test-dir build
   scripts/check-versions.sh
   ```

4. Commit.
5. If this version goes to a package registry, rehearse it before tagging: build the package from a clean clone and look at the files inside. A published version cannot be replaced, so a mistake found later costs another version.
6. Push the commit and rehearse the release: on GitHub, **Actions → Release → Run workflow**. It builds and tests on every system, and publishes nothing.

   ```sh
   git push origin master
   ```

7. Tag the commit and push the tag:

   ```sh
   git tag -a v0.2.0 -m "TunerBase 0.2.0"
   git push origin v0.2.0
   ```

   The tag starts [`release.yml`](../.github/workflows/release.yml), which runs the tests on Linux, macOS, FreeBSD, OpenBSD and NetBSD. If all of them pass, it publishes the GitHub release, with `tuner-cli` for each system and the notes from `CHANGELOG.md`. If anything fails, nothing is published. `test_samples` is always skipped there, because the recordings are not in the repository: run it on your computer.
8. If this version goes to a package registry, publish it there.
9. Run `scripts/check-versions.sh` again. Now nothing should be missing.

## Start the next version

In the first commit of the new work, with 0.3.0 as the example:

1. `VERSION`: `0.3.0-dev`.
2. The four copies: `0.3.0`.
3. `CHANGELOG.md`: open `## 0.3.0-dev` above the last release.
4. Run `scripts/check-versions.sh`.

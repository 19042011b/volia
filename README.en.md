# Volia

The official public repository of the **Volia** programming language.

[Українська версія](README.uk.md) · [English version](README.en.md)

## Repository purpose

This repository publishes official stable components of Volia: language features that are complete, verified, and no longer considered experimental.

Experimental development takes place separately in the private repository.

## Current contents of the public branch

The Volia 0.1 preparation branch currently contains:

- Unicode identifier handling;
- AST, lexer, and parser;
- indentation-based syntax processing;
- semantic analysis;
- native IR and C++ code generation;
- the runtime memory-management core;
- a public C++ frontend with no Python-converter dependency.

The public frontend supports `--tokens`, `--ast`, `--check`, `--ir`, and `--cpp` modes. The runtime headers required to execute generated C++ have been transferred; CI has successfully validated their integration by compiling and running generated code on Ubuntu and Windows. The complete standard-library set and optional GUI/AI components are not yet part of the public build.

## Excluded from the public version

The Python → Volia converter, its source files, CLI modes, dependencies, and tests remain in the private repository. The public frontend does not include or invoke the converter.

## Building

You need CMake 3.16 or newer and a C++17-compatible compiler.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

Example program check:

```sh
./build/volia_frontend --check tests/smoke.volia
```

On Windows, the executable is typically located at `build/Release/volia_frontend.exe`.

## Versioning

The main version is always an integer:

- `1` — the first Volia generation;
- `1.1`, `1.2`, `1.3` — minor updates;
- `2` — the next generation after a major update;
- `2.1`, `2.2` — minor updates in the second generation.

A minor update increases the fractional part by 0.1. A major update increases the main version by 1 and starts a new sequence of minor updates.

## License

The terms of use are provided in [LICENSE](LICENSE). The license text is available in Ukrainian and English.

## Publication status

The `release/0.1-stable-core` branch is a preparation branch, not a completed release. The previous CI run `49089967964` confirmed 14 CTest tests on Ubuntu and Windows. Since then, five negative runtime tests have been added, and filesystem checks have been expanded to cover directory/file metadata, path existence, and last-error state. These new changes have not been run locally or in CI. The current configuration contains 19 tests: six frontend tests and thirteen runtime tests. A regression test now rejects sorting a singleton boolean list; sorting validation is aligned across runtimes, and Unicode text reversal is supported by the interpreter. Unverified assertions now cover collection index boundaries, reversed slice bounds, and empty fields in text splitting, stable dictionary key/value ordering, and key removal, the append alias, and insertion into an empty list. New tests also cover Ukrainian and Latin Unicode case conversion, emoji preservation, and trimming ASCII whitespace. A static comparison found all 94 public registry names in both runtime dispatchers, but this does not replace executing the tests. Numeric conversion was also statically compared: full text parsing, allowed trailing whitespace, rejection of malformed and non-finite values, and no Boolean conversion. The added positive cases have not been executed. GitHub Actions will not be triggered because the available checks quota has been exhausted. The `main` branch remains unchanged until validation is complete and separately approved.

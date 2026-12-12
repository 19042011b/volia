# Volia

The official public repository of the **Volia** programming language.

[Українська версія](README.uk.md) · [English version](README.en.md)

## Repository purpose

This repository publishes official stable components of Volia: language features that are complete, tested, and no longer considered experimental.

Experimental development takes place separately in the private repository.

## Excluded from the public version

The Python → Volia converter is not part of the public distribution and must not be included in this repository.

In the current private implementation, the converter code is directly included in the shared C++ frontend through `volia_python_converter.hpp`. Therefore, the frontend cannot simply be copied in full, as that would publish the converter as well. Before publishing the compiler, the converter must be separated from the public build and its exclusion must be verified.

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

This repository is prepared as the public home of the official Volia project. Stable source components will be added after their contents have been reviewed and experimental parts have been separated. The presence of this README and the license does not mean that the compiler has already been published.

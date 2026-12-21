# Contributing

## Where code goes

| You add | Folder | Also |
|---|---|---|
| a protocol of an existing family | `common/families/<family>/<protocol>/` | a row in `common/core/catalog/catalog.c`, tests, a section in the report |
| a new family | `common/families/<family>/` | catalog rows, report chapter |
| a medium | `common/core/catalog/catalog.c` | its limits with the source and clause |
| anything that calls the operating system | `windows/src/`, `linux/src/` or `macos/src/` | the same function for the other two systems |

The core, the families and the console include only ISO C headers and
`common/platform/platform.h`.

## Coding rules

The report's chapter "Coding standard" gives the sources and reasons.

1. C99 (ISO/IEC 9899:1999), compiled with `-std=c99 -pedantic` and warnings
   as errors in review: `-Wall -Wextra -Wconversion`.
2. MISRA C:2025 as the reference subset, applied as a tailored rule set:
   mandatory rules always, the others where they prevent real faults; each
   departure is written down with its reason.
3. SEI CERT C for input from a bus or a file: check every length against the
   specification limit before any index.
4. Fixed-width types (`stdint.h`) for every field that goes on the wire.
5. No dynamic allocation in `families/`, `core/codec`, `core/link` and in a
   session's request path. Only `core/registry` allocates, when it loads a file.
6. Every function that can fail returns `0` or a negative `BS_E*` code.
7. Every protocol rule carries a comment naming its clause, for example
   `/* Serial Line V1.02, 2.5.1 */`.
8. Every algorithm with published vectors is tested against them.
9. Console output is plain ASCII within 78 columns.

## Tests

`sh <os>/build.sh test` (or `windows\build.bat test`) runs
the unit tests, and on macOS and Linux the end-to-end tests against the
simulator. Continuous integration runs them on all three systems.

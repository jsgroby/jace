# JACE 2.0

JACE 2.0 adds an embedded neural correction to the tuned positional evaluation.
Install the executable for your platform and leave TaperedEval enabled.
No network file, GPU or training software is required.

Jeffrey S. Groby (United States) developed JACE with AI assistance from OpenAI
ChatGPT/Codex. JACE is MIT licensed and originated from Bluefever Software's
VICE tutorial engine. See CREDITS.md for attribution and NEURAL.md for training details.

## Changes since 1.5.2

- Tuned 21 classical evaluation parameters and added offline tuning tools.
- Added a 16-unit network with incremental updates for both colors.
- Kept classical evaluation for positions with six or fewer pieces.

## Match results

At 60+1, one thread and 64 MB per engine, the candidate scored 180/256
and then 361/512 against tuned commit ad0a3c5. The second match used 256
fresh openings with colors reversed. Its estimated gain was +151 ± 28 Elo
against that specific opponent. An independent rating requires external testing.

## Downloads and configuration

Packages target Windows x64/ARM64, Linux x64/ARM64 and macOS ARM64. Choose the
archive matching the test machine; Windows x64 uses jace-windows-x64.exe.
Each archive includes instructions, copyright/license notices, build provenance
and SHA-256 checksums. The staged release executable is smoke-tested before
packaging. macOS binaries are unsigned; Linux builds target Ubuntu 24.04.

Lazy SMP supports Threads 1-4 (default 1), with Hash shared across workers.
For matches use MultiPV=1, Ponder=false, Book=false and TaperedEval=true, and
explicitly set Threads and Hash to the tester's chosen configuration.
MultiPV greater than 1 and console mode search serially. Optional Syzygy WDL/DTZ
probing uses Fathom; set SyzygyPath to separately downloaded table files.
Books and tablebase data are not bundled or required to run the engine.

Source and downloads: https://github.com/jsgroby/jace/releases/tag/v2.0

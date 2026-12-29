# JACE 2.1

JACE 2.1 improves search and speeds up incremental evaluation. It uses the
same embedded neural network as JACE 2.0. Existing UCI settings still work.

## Changes since 2.0

- **ProbCut** checks promising captures with quiescence and a reduced-depth
  search before deciding whether to skip the remaining moves.
- **Singular extensions** spend an extra ply on a move when a search of
  the alternatives finds no close competitor. Each line allows up to two extensions.
- **Faster neural updates** combine piece movements and restore saved
  evaluation totals when undoing moves. A 72-position Apple Silicon benchmark
  measured 3.79% higher search throughput with identical fixed-node results.

## Match results

Each change was tested against its immediate predecessor across 384 opening
pairs with colors reversed, at 60+1 with one thread and 64 MB of hash per engine.

| Change | Wins | Losses | Draws | Score |
|---|---:|---:|---:|---:|
| Neural updates | 214 | 188 | 366 | 51.69% |
| Singular extensions | 239 | 180 | 349 | 53.84% |
| ProbCut | 244 | 158 | 366 | 55.60% |

These are local self-play results. The separate matches do not establish
a combined Elo gain or an independent engine rating.

## Download and play

Choose the archive for your platform, extract it and add the executable as
a UCI engine in your chess GUI. Packages support Windows x64 and ARM64,
Linux x64 and ARM64 (Ubuntu 24.04), and macOS ARM64 (Apple Silicon).
The macOS executable is unsigned. Each archive has a SHA-256 checksum.

Leave TaperedEval enabled to use the embedded network. No separate network,
GPU, book or tablebase files are required. For optional Syzygy support, set
SyzygyPath to your local tablebase directory. Lazy SMP supports 1–4 threads
with shared hash. MultiPV above 1 and console mode use a single thread.

Jeffrey S. Groby developed JACE with AI assistance from OpenAI ChatGPT/Codex.
JACE is MIT licensed and originated from Bluefever Software's VICE tutorial
engine. See [credits](https://github.com/jsgroby/jace/blob/v2.1/CREDITS.md)
and [network details](https://github.com/jsgroby/jace/blob/v2.1/NEURAL.md).

# dna-search-project

C17 implementations of naive, KMP, and Rabin-Karp exact matching for DNA
sequences over uppercase `A`, `C`, `G`, and `T`. Positions are zero-based;
overlapping matches are included. Empty patterns and invalid bases are
reported as errors. Reverse-complement and approximate matching are not
supported.

## Build and run

Requirements: a C compiler with C17 support, GNU Make, and Python 3 for
summarizing benchmark results.

```sh
make
make test
./build/dna-search kmp ATATAT ATAT
```

Expected CLI output:

```text
[0, 2]
```

Choose `naive`, `kmp`, or `rk` as the first argument. For example:

```sh
./build/dna-search rk GATCCGAT GAT
```

Run the AddressSanitizer and UndefinedBehaviorSanitizer test build with:

```sh
make sanitize
```

The regular executable has operation counting disabled. `make test` builds
with counters enabled; `make sanitize` enables counters in its separate test
binary. Counter definitions, ownership, memory accounting, and the benchmark
measurement boundary are documented in [SPEC.md](./SPEC.md).

## Reproduce the experiments

```sh
make experiment
```

This runs the planned 4,050 basic timing measurements and the separate 1,350
near-miss measurements. It also runs a distinct counter-enabled pass and
checks that all three algorithms return identical complete position lists
outside the timed interval. Results are written to `results/`:

* `raw_timings.csv` — 4,050 basic time samples
* `near_miss_timings.csv` — 1,350 repeated-text near-miss samples
* `operation_counts.csv` and `near_miss_operation_counts.csv` — separate
  counter-run results
* `summary.csv` — per-input medians and five-seed median ranges
* `runtime.svg` and `character_comparisons.svg` — generated graphs
* `environment.txt` — host, compiler, options, seeds, and measurement scope

The raw timing CSVs record the repetition and rotated algorithm order for
each sample.

The random datasets use fixed seeds. Repeated `AT` and near-miss inputs are
the same across seed labels; this is recorded in `environment.txt`.
`make experiment` can be rerun to regenerate and replace these result files.
See [PLAN.md](./PLAN.md) for experiment conditions and aggregation details.

Regenerate only the graphs from the existing summary, without rerunning the
experiments or rewriting CSV files:

```sh
python3 bench/summarize.py --graphs-only results
```

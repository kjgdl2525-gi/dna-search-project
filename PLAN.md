# Project plan

## Implementation and verification

1. Define the shared C17 API, input validation, status reporting, result
   ownership, and checked maximum-capacity output allocation.
2. Implement naive search, KMP prefix-function search with overlap handling,
   and base-5 Rabin-Karp with safe modular arithmetic and character
   verification after hash matches.
3. Add fixed-answer edge-case tests, invalid-input tests, a forced
   Rabin-Karp collision test, deterministic generated differential tests,
   and repeated near-match coverage.
4. Separate shared input validation/result-buffer allocation from a common
   prepared-search runner. Keep public API behavior intact and call the same
   prepared-search runner from the benchmark.
5. Build counter-free timing and counter-enabled operation-count executables
   separately, as well as regular and sanitizer test binaries.
6. Run warning-enabled C17 builds, the regular and sanitizer test suites,
   and the documented `ATATAT` / `ATAT` CLI example.

## Test plan

The automated suite covers known answers, first/last positions, no match,
overlaps, a homopolymer, one-base patterns, `n=m`, `n<m`, empty text, empty
pattern, invalid text and pattern bases, a deliberately colliding
Rabin-Karp hash, 500 fixed-seed small generated inputs checked against an
independent simple reference, and long repeated near-matches that fail at
the final character.

## Experiment

Run DNA lengths 10,000 / 100,000 / 1,000,000 and pattern lengths 5 / 20 /
100 with three sequence classes: uniform random DNA, A/T-biased DNA, and
repeated `AT`. For A/T bias use P(A)=P(T)=0.4 and P(C)=P(G)=0.1. Extract
the default pattern from the midpoint of each generated DNA and record the
match count. Use five fixed seeds per condition, one untimed full-position
list equality check per algorithm/input (also the warm-up), and ten timed
runs per algorithm/input. Rotate the first algorithm in each repetition.
The basic experiment therefore has
27 conditions × 5 inputs × 3 algorithms × 10 timed runs = 4,050 samples.

Measure preprocessing and search, but exclude input generation, result
printing, and correctness validation. Change algorithm execution order
between repetitions. Report median runtime and the range across seeds.
Use counter-enabled builds only for operation-count measurements and
counter-free builds for timing. Input validation and shared result-buffer
allocation are also outside the timed interval. Check all three complete
position lists for equality outside timing. Counter runs are a distinct pass.
Do not interpret counter-build timings as algorithm runtimes.

Run a separate repeated-text near-miss experiment. For every listed text
length, pattern length, and seed, the text consists only of `A`; the pattern
is `A` repeated `m-1` times followed by `C`. Thus the mismatch is at the
last pattern character, and the expected match count is zero. This adds
9 conditions × 5 seed labels × 3 algorithms × 10 runs = 1,350 timing
samples. Repeated `AT` and near-miss inputs are intentionally identical
across seed labels; their seeds identify repetitions, not distinct generated
sequences.

The runner writes separate basic and near-miss timing/counter CSVs. The
summary contains a median for every seed/input/algorithm and the min, max,
and range of the five seed medians for that condition. SVG charts show
runtime and character-comparison counts; comparison counts come from the
separate counter build. See `make experiment` in the README for execution.

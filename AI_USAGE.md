# AI usage

## Request

The user requested restructuring the measurement boundary, running the
planned benchmark and a separate repetitive near-miss benchmark, generating
CSV summaries and graphs, updating documentation, and rerunning normal and
sanitizer tests. That request excluded a commit, merge, push, and standalone
final-report file.

## Work performed

AI assistance was used to split shared input/result preparation from the
prepared algorithm runner, add separate counter-free timing and
counter-enabled benchmark builds, implement the benchmark and CSV/SVG
summarizer, update project documentation, and perform the checks and runs
reported for this task. The benchmark excludes validation, input creation,
and common result-buffer allocation from timing; it verifies complete output
lists before measurements. The equality-verification pass also serves as the
single untimed warm-up per algorithm/input. Search result-position writes
remain inside the timed interval.

## Validation and experiment performed

* `make clean all test sanitize benchmark-tools`: warning-enabled C17 builds
  completed without warnings; 1,553 tests passed in both regular and
  AddressSanitizer/UndefinedBehaviorSanitizer builds.
* `./build/dna-search kmp ATATAT ATAT` printed `[0, 2]`.
* `make experiment` produced 4,050 basic timing samples plus 1,350 separate
  near-miss samples, with one counter pass per input/algorithm. The runner
  verified matching position lists across all three algorithms outside the
  timed interval; CSV row counts, order rotation, counters, and SVG XML were
  independently checked.
* Recorded environment: Linux x86_64, AMD EPYC 7763, GCC 13.3.0, `-std=c17
  -O2 -Wall -Wextra -Wpedantic`; seeds are recorded in `results/environment.txt`.
  Reproduction command: `make experiment`.
* At n=1,000,000 and m=100, the basic AT-repeat medians were 21.967 ms
  (naive), 1.084 ms (KMP), and 24.571 ms (Rabin-Karp). The separate
  last-character near-miss medians were 39.346 ms, 1.876 ms, and 4.477 ms,
  respectively. Counts and timings are empirical; results are not adjusted
  to fit asymptotic expectations. Rabin-Karp has modular arithmetic overhead,
  and repeated true candidates incur character verification and result
  recording; these help explain why its observed time need not be lowest
  despite few comparisons in random inputs.
* Outputs: `results/raw_timings.csv`, `results/near_miss_timings.csv`,
  `results/operation_counts.csv`,
  `results/near_miss_operation_counts.csv`, `results/summary.csv`,
  `results/runtime.svg`, `results/character_comparisons.svg`, and
  `results/environment.txt`.

No commit, merge, or push was performed during the experiment implementation.

## Graph update

The character-comparison chart now derives logarithmic bounds from positive
counts only. Zero-valued points are drawn at the baseline and labeled
“0 comparisons”; line segments stop at those points and resume afterward,
so no line crosses a zero. The x-axis now explains `n/m` and the `k` scale.
Added `python3 bench/summarize.py --graphs-only results` to regenerate the
graphs using the existing summary without rewriting CSVs or rerunning the
experiment. Regenerated both SVG graphs with that command; the original CSV
measurements were preserved. No commit, merge, or push was performed during
that graph-update step.

## Submission

The user subsequently requested committing the source, tests, experiment
scripts, measured CSVs, updated SVGs, and documentation; merging the feature
branch into `main`; and pushing to `origin/main`, while excluding build
outputs and the review ZIP. No performance experiment is rerun for that
submission.

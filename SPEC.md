# DNA exact-pattern search specification

## Scope and input

Implement exact matching of a non-empty pattern in a DNA text with the
alphabet `A`, `C`, `G`, and `T`. Inputs are case-sensitive. Reverse-complement
search and approximate matching are out of scope. Match positions are
zero-based and overlapping matches are included.

The C API takes byte pointers and explicit `size_t` lengths. The pattern must
not be empty. A null pattern, or a null text with nonzero length, is an
invalid argument; a null text with zero length is valid. Every supplied
character is validated, including when the text is shorter than the pattern.
An empty text or `text_length < pattern_length` yields a successful empty
result. On errors, a valid result object is reset to `{NULL, 0}`.

## Public interface and result ownership

`include/dna_search.h` declares `dna_search_naive`, `dna_search_kmp`,
`dna_search_rabin_karp`, and `dna_search_rabin_karp_with_modulus`. All use
the same input lengths, status type, result representation, and optional
statistics structure. The result is an owned array of `size_t` positions plus
a `size_t` count. The caller releases it with `dna_search_result_free`.
Initialize an output result as `{NULL, 0}` before its first use, and free a
successful result with `dna_search_result_free` before reusing that object.

Shared validation and output allocation are performed before any algorithm
runs. The result capacity is the maximum possible match count
(`text_length - pattern_length + 1`); multiplication is checked before
allocation. Allocation and size-overflow failures are explicit statuses.
KMP's prefix array is separately checked and freed; failure frees the
already-allocated result as well. No input memory is owned or modified.

## Algorithms

* **Naive:** tests every candidate start and compares characters until a
  mismatch or full match.
* **KMP:** builds the prefix function `pi` for the pattern, scans the text,
  and resets to `pi[m - 1]` after a match so overlaps are retained.
* **Rabin-Karp:** encodes `A=1`, `C=2`, `G=3`, `T=4`, uses base 5 and default
  prime modulus 1,000,000,007. The modulus test entry point accepts values
  from 2 through `UINT32_MAX`. Hash products use `uint64_t`; since each
  modular operand is below a 32-bit modulus, their products and the
  base-5 update fit in `uint64_t`. Equal hashes are always verified by
  comparing the actual characters.

## Counters and memory accounting

Builds with `DNA_SEARCH_COUNT_OPS` enabled record saturating `uint64_t`
counters: character comparisons during text search / Rabin-Karp candidate
verification (`text_pattern_comparisons`), KMP prefix-building character
comparisons (`kmp_preprocessing_comparisons`), Rabin-Karp hash-equal
candidates verified, and actual matches. `hash_updates` counts rolling-hash
updates when moving one window; it excludes initial text/pattern hash
construction and highest-power calculation. Without the macro, counter
initialization and increment code is compiled out; use that build for timing.
The ordinary CLI is built without counters. Counters do not alter search
results.

“Additional algorithm space” excludes input and the shared output array.
Naive uses O(1), KMP uses O(pattern length) for its prefix table, and
Rabin-Karp uses O(1).

## Benchmark measurement boundary

The public API retains validation and allocation/error handling. The
benchmark separately validates each input and allocates each common result
buffer before timing, then calls the same internal algorithm runner as the
public API. Timed work includes algorithm preprocessing and search, including
KMP prefix-table allocation/construction and Rabin-Karp highest-power and
initial-hash construction. It excludes input generation, DNA validation,
result-buffer allocation, console/CSV output, and correctness comparison. One
counter-enabled build is run separately for operation counts; timing uses a
counter-free build.

The one untimed full-result equality check per input also serves as each
algorithm's single warm-up. Storing matching positions in the already
allocated result buffer is part of the search and remains within the timed
interval; only allocating that buffer is excluded.

The reported `character_comparisons` chart sums text-search comparisons and
KMP preprocessing comparisons, so it includes KMP's pattern preprocessing.
Operation counts are collected in a separate pass and are not repeated for
each timing sample.

## Errors and CLI

The API reports empty patterns, invalid arguments, invalid DNA bases,
allocation failures, and output-size overflow with distinct statuses. The
CLI syntax is:

```text
build/dna-search <naive|kmp|rk> <DNA_TEXT> <PATTERN>
```

It prints a position list such as `[0, 2]`; invalid invocation or input is
reported on stderr with a nonzero exit status.

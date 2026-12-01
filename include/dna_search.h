#ifndef DNA_SEARCH_H
#define DNA_SEARCH_H

#include <stddef.h>
#include <stdint.h>

#define DNA_SEARCH_DEFAULT_RK_MODULUS UINT32_C(1000000007)

typedef enum {
    DNA_SEARCH_OK = 0,
    DNA_SEARCH_INVALID_ARGUMENT,
    DNA_SEARCH_EMPTY_PATTERN,
    DNA_SEARCH_INVALID_BASE,
    DNA_SEARCH_ALLOCATION_FAILURE,
    DNA_SEARCH_SIZE_OVERFLOW
} dna_search_status;

typedef struct {
    /*
     * Owned output. Initialize to {NULL, 0}; call dna_search_result_free
     * before reusing a result object that owns a successful result.
     */
    size_t *positions;
    size_t count;
} dna_search_result;

typedef struct {
    uint64_t text_pattern_comparisons;
    uint64_t kmp_preprocessing_comparisons;
    /* Rolling window shifts only; initial hash construction is excluded. */
    uint64_t hash_updates;
    uint64_t rk_verified_candidates;
    uint64_t actual_matches;
} dna_search_stats;

dna_search_status dna_search_naive(
    const char *text, size_t text_length,
    const char *pattern, size_t pattern_length,
    dna_search_result *result, dna_search_stats *stats);

dna_search_status dna_search_kmp(
    const char *text, size_t text_length,
    const char *pattern, size_t pattern_length,
    dna_search_result *result, dna_search_stats *stats);

dna_search_status dna_search_rabin_karp(
    const char *text, size_t text_length,
    const char *pattern, size_t pattern_length,
    dna_search_result *result, dna_search_stats *stats);

/* A modulus below 2 is invalid. This entry point also supports collision tests. */
dna_search_status dna_search_rabin_karp_with_modulus(
    const char *text, size_t text_length,
    const char *pattern, size_t pattern_length,
    uint32_t modulus,
    dna_search_result *result, dna_search_stats *stats);

void dna_search_result_free(dna_search_result *result);
const char *dna_search_status_string(dna_search_status status);

#endif

#ifndef DNA_SEARCH_INTERNAL_H
#define DNA_SEARCH_INTERNAL_H

#include "dna_search.h"

typedef enum {
    DNA_SEARCH_ALGORITHM_NAIVE = 0,
    DNA_SEARCH_ALGORITHM_KMP,
    DNA_SEARCH_ALGORITHM_RABIN_KARP
} dna_search_algorithm;

dna_search_status dna_search_prepare_inputs(
    const char *text, size_t text_length,
    const char *pattern, size_t pattern_length,
    dna_search_result *result, size_t *candidate_count);

dna_search_status dna_search_run_prepared(
    dna_search_algorithm algorithm,
    const char *text, size_t text_length,
    const char *pattern, size_t pattern_length,
    size_t candidate_count, uint32_t modulus,
    dna_search_result *result, dna_search_stats *stats);

#endif

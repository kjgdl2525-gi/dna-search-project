#include "dna_search.h"
#include "dna_search_internal.h"

#include <stdbool.h>
#include <stdlib.h>
#include <string.h>

#ifdef DNA_SEARCH_COUNT_OPS
static void count_one(uint64_t *counter)
{
    if (counter != NULL && *counter != UINT64_MAX) {
        ++*counter;
    }
}
#define COUNT(stats, field) count_one((stats) == NULL ? NULL : &(stats)->field)
#else
#define COUNT(stats, field) ((void)(stats))
#endif

static void initialize_stats(dna_search_stats *stats)
{
#ifdef DNA_SEARCH_COUNT_OPS
    if (stats != NULL) {
        memset(stats, 0, sizeof(*stats));
    }
#else
    (void)stats;
#endif
}

static unsigned int base_value(char base)
{
    switch (base) {
    case 'A':
        return 1U;
    case 'C':
        return 2U;
    case 'G':
        return 3U;
    case 'T':
        return 4U;
    default:
        return 0U;
    }
}

static bool valid_dna(const char *sequence, size_t length)
{
    size_t i;

    for (i = 0U; i < length; ++i) {
        if (base_value(sequence[i]) == 0U) {
            return false;
        }
    }
    return true;
}

static dna_search_status prepare_search(
    const char *text, size_t text_length,
    const char *pattern, size_t pattern_length,
    dna_search_result *result,
    size_t *candidate_count)
{
    size_t capacity;

    if (result == NULL) {
        return DNA_SEARCH_INVALID_ARGUMENT;
    }
    result->positions = NULL;
    result->count = 0U;

    if (pattern_length == 0U) {
        return DNA_SEARCH_EMPTY_PATTERN;
    }
    if (pattern == NULL || (text == NULL && text_length != 0U)) {
        return DNA_SEARCH_INVALID_ARGUMENT;
    }
    if (!valid_dna(pattern, pattern_length) ||
        (text_length != 0U && !valid_dna(text, text_length))) {
        return DNA_SEARCH_INVALID_BASE;
    }
    if (text_length < pattern_length) {
        *candidate_count = 0U;
        return DNA_SEARCH_OK;
    }

    capacity = text_length - pattern_length + 1U;
    if (capacity > SIZE_MAX / sizeof(*result->positions)) {
        return DNA_SEARCH_SIZE_OVERFLOW;
    }
    result->positions = malloc(capacity * sizeof(*result->positions));
    if (result->positions == NULL) {
        return DNA_SEARCH_ALLOCATION_FAILURE;
    }
    *candidate_count = capacity;
    return DNA_SEARCH_OK;
}

dna_search_status dna_search_prepare_inputs(
    const char *text, size_t text_length,
    const char *pattern, size_t pattern_length,
    dna_search_result *result, size_t *candidate_count)
{
    return prepare_search(text, text_length, pattern, pattern_length,
                          result, candidate_count);
}

static void discard_result(dna_search_result *result)
{
    free(result->positions);
    result->positions = NULL;
    result->count = 0U;
}

static dna_search_status allocate_prefix(
    size_t pattern_length, size_t **prefix)
{
    if (pattern_length > SIZE_MAX / sizeof(**prefix)) {
        return DNA_SEARCH_SIZE_OVERFLOW;
    }
    *prefix = malloc(pattern_length * sizeof(**prefix));
    if (*prefix == NULL) {
        return DNA_SEARCH_ALLOCATION_FAILURE;
    }
    return DNA_SEARCH_OK;
}

static dna_search_status run_naive(
    const char *text, const char *pattern, size_t pattern_length,
    size_t candidate_count, dna_search_result *result,
    dna_search_stats *stats)
{
    size_t start;

    for (start = 0U; start < candidate_count; ++start) {
        size_t j;
        for (j = 0U; j < pattern_length; ++j) {
            COUNT(stats, text_pattern_comparisons);
            if (text[start + j] != pattern[j]) {
                break;
            }
        }
        if (j == pattern_length) {
            result->positions[result->count++] = start;
            COUNT(stats, actual_matches);
        }
    }
    return DNA_SEARCH_OK;
}

static dna_search_status run_kmp(
    const char *text, size_t text_length,
    const char *pattern, size_t pattern_length,
    size_t candidate_count, dna_search_result *result,
    dna_search_stats *stats)
{
    size_t *prefix = NULL;
    size_t i;
    size_t matched = 0U;
    dna_search_status status;

    if (candidate_count == 0U) {
        return DNA_SEARCH_OK;
    }

    status = allocate_prefix(pattern_length, &prefix);
    if (status != DNA_SEARCH_OK) {
        discard_result(result);
        return status;
    }

    prefix[0] = 0U;
    for (i = 1U; i < pattern_length; ++i) {
        bool matched_current = false;

        while (matched > 0U) {
            COUNT(stats, kmp_preprocessing_comparisons);
            if (pattern[i] == pattern[matched]) {
                ++matched;
                matched_current = true;
                break;
            }
            matched = prefix[matched - 1U];
        }
        if (!matched_current) {
            COUNT(stats, kmp_preprocessing_comparisons);
            if (pattern[i] == pattern[0]) {
                ++matched;
            }
        }
        prefix[i] = matched;
    }

    matched = 0U;
    for (i = 0U; i < text_length; ++i) {
        bool matched_current = false;

        while (matched > 0U) {
            COUNT(stats, text_pattern_comparisons);
            if (text[i] == pattern[matched]) {
                ++matched;
                matched_current = true;
                break;
            }
            matched = prefix[matched - 1U];
        }
        if (!matched_current) {
            COUNT(stats, text_pattern_comparisons);
            if (text[i] == pattern[0]) {
                ++matched;
            }
        }
        if (matched == pattern_length) {
            result->positions[result->count++] = i + 1U - pattern_length;
            COUNT(stats, actual_matches);
            matched = prefix[matched - 1U];
        }
    }

    free(prefix);
    return DNA_SEARCH_OK;
}

static uint64_t hash_sequence(
    const char *sequence, size_t length, uint32_t modulus)
{
    uint64_t hash = 0U;
    size_t i;

    for (i = 0U; i < length; ++i) {
        hash = (hash * UINT64_C(5) + base_value(sequence[i])) % modulus;
    }
    return hash;
}

static dna_search_status run_rabin_karp(
    const char *text,
    const char *pattern, size_t pattern_length,
    size_t candidate_count, uint32_t modulus,
    dna_search_result *result, dna_search_stats *stats)
{
    size_t start;
    size_t i;
    uint64_t highest_power = 1U;
    uint64_t pattern_hash;
    uint64_t text_hash;
    if (candidate_count == 0U) {
        return DNA_SEARCH_OK;
    }

    for (i = 1U; i < pattern_length; ++i) {
        highest_power = (highest_power * UINT64_C(5)) % modulus;
    }
    pattern_hash = hash_sequence(pattern, pattern_length, modulus);
    text_hash = hash_sequence(text, pattern_length, modulus);

    for (start = 0U; start < candidate_count; ++start) {
        if (text_hash == pattern_hash) {
            size_t j;
            COUNT(stats, rk_verified_candidates);
            for (j = 0U; j < pattern_length; ++j) {
                COUNT(stats, text_pattern_comparisons);
                if (text[start + j] != pattern[j]) {
                    break;
                }
            }
            if (j == pattern_length) {
                result->positions[result->count++] = start;
                COUNT(stats, actual_matches);
            }
        }

        if (start + 1U < candidate_count) {
            uint64_t outgoing = (base_value(text[start]) * highest_power)
                % modulus;
            uint64_t incoming = base_value(text[start + pattern_length]);

            if (text_hash < outgoing) {
                text_hash = text_hash + modulus - outgoing;
            } else {
                text_hash -= outgoing;
            }
            text_hash = (text_hash * UINT64_C(5) + incoming) % modulus;
            COUNT(stats, hash_updates);
        }
    }
    return DNA_SEARCH_OK;
}

static dna_search_status run_public_search(
    dna_search_algorithm algorithm,
    const char *text, size_t text_length,
    const char *pattern, size_t pattern_length,
    uint32_t modulus, dna_search_result *result,
    dna_search_stats *stats)
{
    size_t candidate_count = 0U;
    dna_search_status status;

    initialize_stats(stats);
    status = dna_search_prepare_inputs(text, text_length, pattern,
                                       pattern_length, result,
                                       &candidate_count);
    if (status != DNA_SEARCH_OK) {
        return status;
    }
    return dna_search_run_prepared(algorithm, text, text_length,
                                   pattern, pattern_length, candidate_count,
                                   modulus, result, stats);
}

dna_search_status dna_search_run_prepared(
    dna_search_algorithm algorithm,
    const char *text, size_t text_length,
    const char *pattern, size_t pattern_length,
    size_t candidate_count, uint32_t modulus,
    dna_search_result *result, dna_search_stats *stats)
{
    if (result == NULL) {
        initialize_stats(stats);
        return DNA_SEARCH_INVALID_ARGUMENT;
    }
    result->count = 0U;
    initialize_stats(stats);

    switch (algorithm) {
    case DNA_SEARCH_ALGORITHM_NAIVE:
        return run_naive(text, pattern, pattern_length, candidate_count,
                         result, stats);
    case DNA_SEARCH_ALGORITHM_KMP:
        return run_kmp(text, text_length, pattern, pattern_length,
                       candidate_count, result, stats);
    case DNA_SEARCH_ALGORITHM_RABIN_KARP:
        if (modulus < 2U) {
            return DNA_SEARCH_INVALID_ARGUMENT;
        }
        return run_rabin_karp(text, pattern, pattern_length,
                              candidate_count, modulus, result, stats);
    default:
        return DNA_SEARCH_INVALID_ARGUMENT;
    }
}

dna_search_status dna_search_naive(
    const char *text, size_t text_length,
    const char *pattern, size_t pattern_length,
    dna_search_result *result, dna_search_stats *stats)
{
    return run_public_search(DNA_SEARCH_ALGORITHM_NAIVE, text, text_length,
                             pattern, pattern_length, 0U, result, stats);
}

dna_search_status dna_search_kmp(
    const char *text, size_t text_length,
    const char *pattern, size_t pattern_length,
    dna_search_result *result, dna_search_stats *stats)
{
    return run_public_search(DNA_SEARCH_ALGORITHM_KMP, text, text_length,
                             pattern, pattern_length, 0U, result, stats);
}

dna_search_status dna_search_rabin_karp_with_modulus(
    const char *text, size_t text_length,
    const char *pattern, size_t pattern_length,
    uint32_t modulus,
    dna_search_result *result, dna_search_stats *stats)
{
    if (modulus < 2U) {
        if (result != NULL) {
            result->positions = NULL;
            result->count = 0U;
        }
        initialize_stats(stats);
        return DNA_SEARCH_INVALID_ARGUMENT;
    }
    return run_public_search(DNA_SEARCH_ALGORITHM_RABIN_KARP, text,
                             text_length, pattern, pattern_length, modulus,
                             result, stats);
}

dna_search_status dna_search_rabin_karp(
    const char *text, size_t text_length,
    const char *pattern, size_t pattern_length,
    dna_search_result *result, dna_search_stats *stats)
{
    return run_public_search(DNA_SEARCH_ALGORITHM_RABIN_KARP, text,
                             text_length, pattern, pattern_length,
                             DNA_SEARCH_DEFAULT_RK_MODULUS, result, stats);
}

void dna_search_result_free(dna_search_result *result)
{
    if (result != NULL) {
        free(result->positions);
        result->positions = NULL;
        result->count = 0U;
    }
}

const char *dna_search_status_string(dna_search_status status)
{
    switch (status) {
    case DNA_SEARCH_OK:
        return "success";
    case DNA_SEARCH_INVALID_ARGUMENT:
        return "invalid argument";
    case DNA_SEARCH_EMPTY_PATTERN:
        return "pattern must not be empty";
    case DNA_SEARCH_INVALID_BASE:
        return "DNA sequences may contain only A, C, G, and T";
    case DNA_SEARCH_ALLOCATION_FAILURE:
        return "memory allocation failed";
    case DNA_SEARCH_SIZE_OVERFLOW:
        return "result buffer size overflow";
    default:
        return "unknown search error";
    }
}

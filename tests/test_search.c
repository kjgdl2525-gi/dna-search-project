#include "dna_search.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef dna_search_status (*search_function)(
    const char *, size_t, const char *, size_t,
    dna_search_result *, dna_search_stats *);

static const search_function algorithms[] = {
    dna_search_naive,
    dna_search_kmp,
    dna_search_rabin_karp
};

static const char *const algorithm_names[] = {"naive", "KMP", "Rabin-Karp"};
static size_t checks;

static void fail(const char *message, const char *algorithm)
{
    fprintf(stderr, "FAIL (%s): %s\n", algorithm, message);
    exit(EXIT_FAILURE);
}

static void expect_search(
    search_function search, const char *name,
    const char *text, const char *pattern,
    dna_search_status expected_status,
    const size_t *expected_positions, size_t expected_count)
{
    dna_search_result result = {NULL, 0U};
    dna_search_status status = search(
        text, strlen(text), pattern, strlen(pattern), &result, NULL);
    size_t i;

    ++checks;
    if (status != expected_status) {
        fail("unexpected status", name);
    }
    if (status == DNA_SEARCH_OK) {
        if (result.count != expected_count) {
            fprintf(stderr, "text=%s pattern=%s expected=%zu actual=%zu\n",
                    text, pattern, expected_count, result.count);
            for (i = 0U; i < result.count; ++i) {
                fprintf(stderr, "  actual[%zu]=%zu\n", i, result.positions[i]);
            }
            dna_search_result_free(&result);
            fail("unexpected number of matches", name);
        }
        for (i = 0U; i < expected_count; ++i) {
            if (result.positions[i] != expected_positions[i]) {
                dna_search_result_free(&result);
                fail("unexpected match position", name);
            }
        }
    } else if (result.positions != NULL || result.count != 0U) {
        dna_search_result_free(&result);
        fail("error result was not empty", name);
    }
    dna_search_result_free(&result);
}

static void expect_all(
    const char *label, const char *text, const char *pattern,
    const size_t *expected_positions, size_t expected_count)
{
    size_t i;

    (void)label;
    for (i = 0U; i < sizeof(algorithms) / sizeof(algorithms[0]); ++i) {
        expect_search(algorithms[i], algorithm_names[i], text, pattern,
                      DNA_SEARCH_OK, expected_positions, expected_count);
    }
}

static uint32_t next_random(uint32_t *state)
{
    uint32_t value = *state;
    value ^= value << 13;
    value ^= value >> 17;
    value ^= value << 5;
    *state = value;
    return value;
}

static void reference_search(
    const char *text, size_t text_length,
    const char *pattern, size_t pattern_length,
    size_t *positions, size_t *count)
{
    size_t start;

    *count = 0U;
    if (pattern_length == 0U || text_length < pattern_length) {
        return;
    }
    for (start = 0U; start <= text_length - pattern_length; ++start) {
        size_t j;
        for (j = 0U; j < pattern_length; ++j) {
            if (text[start + j] != pattern[j]) {
                break;
            }
        }
        if (j == pattern_length) {
            positions[(*count)++] = start;
        }
    }
}

static void test_generated_inputs(void)
{
    static const char bases[] = "ACGT";
    uint32_t state = UINT32_C(0x5EED1234);
    size_t case_index;

    for (case_index = 0U; case_index < 500U; ++case_index) {
        char text[25];
        char pattern[10];
        size_t expected[25];
        size_t expected_count;
        size_t text_length = next_random(&state) % 25U;
        size_t pattern_length = 1U + next_random(&state) % 9U;
        size_t i;
        size_t algorithm_index;

        for (i = 0U; i < text_length; ++i) {
            text[i] = bases[next_random(&state) % 4U];
        }
        text[text_length] = '\0';
        for (i = 0U; i < pattern_length; ++i) {
            pattern[i] = bases[next_random(&state) % 4U];
        }
        pattern[pattern_length] = '\0';

        reference_search(text, text_length, pattern, pattern_length,
                         expected, &expected_count);
        for (algorithm_index = 0U;
             algorithm_index < sizeof(algorithms) / sizeof(algorithms[0]);
             ++algorithm_index) {
            expect_search(algorithms[algorithm_index],
                          algorithm_names[algorithm_index], text, pattern,
                          DNA_SEARCH_OK, expected, expected_count);
        }
    }
}

static void test_invalid_inputs(void)
{
    size_t i;

    for (i = 0U; i < sizeof(algorithms) / sizeof(algorithms[0]); ++i) {
        expect_search(algorithms[i], algorithm_names[i], "ACGT", "",
                      DNA_SEARCH_EMPTY_PATTERN, NULL, 0U);
        expect_search(algorithms[i], algorithm_names[i], "ACNX", "AC",
                      DNA_SEARCH_INVALID_BASE, NULL, 0U);
        expect_search(algorithms[i], algorithm_names[i], "ACGT", "AN",
                      DNA_SEARCH_INVALID_BASE, NULL, 0U);
        expect_search(algorithms[i], algorithm_names[i], "", "A",
                      DNA_SEARCH_OK, NULL, 0U);
        expect_search(algorithms[i], algorithm_names[i], "AC", "ACG",
                      DNA_SEARCH_OK, NULL, 0U);
    }
}

static void test_null_arguments(void)
{
    size_t i;

    for (i = 0U; i < sizeof(algorithms) / sizeof(algorithms[0]); ++i) {
        dna_search_result result = {NULL, 0U};
        dna_search_status status = algorithms[i](
            NULL, 1U, "A", 1U, &result, NULL);

        ++checks;
        if (status != DNA_SEARCH_INVALID_ARGUMENT ||
            result.positions != NULL || result.count != 0U) {
            dna_search_result_free(&result);
            fail("null text with nonzero length was accepted",
                 algorithm_names[i]);
        }

        status = algorithms[i]("A", 1U, NULL, 1U, &result, NULL);
        ++checks;
        if (status != DNA_SEARCH_INVALID_ARGUMENT ||
            result.positions != NULL || result.count != 0U) {
            dna_search_result_free(&result);
            fail("null pattern was accepted", algorithm_names[i]);
        }

        status = algorithms[i](NULL, 0U, "A", 1U, &result, NULL);
        ++checks;
        if (status != DNA_SEARCH_OK || result.count != 0U) {
            dna_search_result_free(&result);
            fail("null empty text was rejected", algorithm_names[i]);
        }
        dna_search_result_free(&result);
    }
}

static void test_hash_collision(void)
{
    dna_search_result result = {NULL, 0U};
    dna_search_stats stats;
    dna_search_status status = dna_search_rabin_karp_with_modulus(
        "G", 1U, "A", 1U, 2U, &result, &stats);

    ++checks;
    if (status != DNA_SEARCH_OK || result.count != 0U) {
        dna_search_result_free(&result);
        fail("a hash collision was reported as a match", "Rabin-Karp");
    }
#ifdef DNA_SEARCH_COUNT_OPS
    if (stats.rk_verified_candidates != 1U || stats.actual_matches != 0U ||
        stats.text_pattern_comparisons != 1U) {
        dna_search_result_free(&result);
        fail("collision verification counters are incorrect", "Rabin-Karp");
    }
#endif
    dna_search_result_free(&result);
}

static void test_counter_definitions(void)
{
#ifdef DNA_SEARCH_COUNT_OPS
    dna_search_result result = {NULL, 0U};
    dna_search_stats stats;
    dna_search_status status = dna_search_rabin_karp(
        "ATATAT", 6U, "ATAT", 4U, &result, &stats);

    ++checks;
    if (status != DNA_SEARCH_OK || result.count != 2U ||
        stats.hash_updates != 2U ||
        stats.rk_verified_candidates != 2U ||
        stats.actual_matches != 2U ||
        stats.text_pattern_comparisons != 8U) {
        dna_search_result_free(&result);
        fail("Rabin-Karp counter meanings changed", "Rabin-Karp");
    }
    dna_search_result_free(&result);
#endif
}

int main(void)
{
    static const size_t first_last[] = {0U, 5U};
    static const size_t overlapping[] = {0U, 2U};
    static const size_t all_same[] = {0U, 1U, 2U, 3U};
    static const size_t one_character[] = {0U, 2U};
    static const size_t whole_text[] = {0U};
    static const size_t almost_match[] = {80U};
    char repetitive_text[102];
    char repetitive_pattern[22];
    size_t i;

    expect_all("first and last", "GATCCGAT", "GAT", first_last, 2U);
    expect_all("not found", "ACGTACGT", "TTT", NULL, 0U);
    expect_all("overlapping", "ATATAT", "ATAT", overlapping, 2U);
    expect_all("all bases identical", "AAAAAA", "AAA", all_same, 4U);
    expect_all("one base pattern", "ACAC", "A", one_character, 2U);
    expect_all("text equals pattern", "GATTACA", "GATTACA", whole_text, 1U);
    expect_all("empty text", "", "A", NULL, 0U);
    expect_all("pattern longer than text", "AC", "ACG", NULL, 0U);

    for (i = 0U; i < 100U; ++i) {
        repetitive_text[i] = 'A';
    }
    repetitive_text[100] = 'C';
    repetitive_text[101] = '\0';
    for (i = 0U; i < 20U; ++i) {
        repetitive_pattern[i] = 'A';
    }
    repetitive_pattern[20] = 'C';
    repetitive_pattern[21] = '\0';
    expect_all("repeated near-matches", repetitive_text, repetitive_pattern,
               almost_match, 1U);

    test_invalid_inputs();
    test_null_arguments();
    test_hash_collision();
    test_counter_definitions();
    test_generated_inputs();

    printf("All %zu checks passed.\n", checks);
    return EXIT_SUCCESS;
}

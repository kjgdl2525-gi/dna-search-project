#define _POSIX_C_SOURCE 200809L

#include "dna_search_internal.h"

#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define REPETITIONS 10U
#define SEED_COUNT 5U
#define ALGORITHM_COUNT 3U

static const size_t text_lengths[] = {10000U, 100000U, 1000000U};
static const size_t pattern_lengths[] = {5U, 20U, 100U};
static const uint64_t seeds[SEED_COUNT] = {
    UINT64_C(20261201), UINT64_C(20261213), UINT64_C(20261229),
    UINT64_C(20270107), UINT64_C(20270119)
};
static const dna_search_algorithm algorithms[ALGORITHM_COUNT] = {
    DNA_SEARCH_ALGORITHM_NAIVE,
    DNA_SEARCH_ALGORITHM_KMP,
    DNA_SEARCH_ALGORITHM_RABIN_KARP
};
static const char *const algorithm_names[ALGORITHM_COUNT] = {
    "naive", "kmp", "rabin_karp"
};
static const char *const dataset_names[] = {
    "uniform", "at_biased", "at_repeat", "repeat_last_mismatch"
};

typedef enum {
    DATASET_UNIFORM = 0,
    DATASET_AT_BIASED,
    DATASET_AT_REPEAT,
    DATASET_REPEAT_LAST_MISMATCH
} dataset_kind;

typedef struct {
    const char *experiment;
    dataset_kind dataset;
    size_t text_length;
    size_t pattern_length;
    size_t seed_index;
    uint64_t seed;
} case_info;

static uint64_t random_next(uint64_t *state)
{
    uint64_t value = *state;

    value += UINT64_C(0x9E3779B97F4A7C15);
    value = (value ^ (value >> 30U)) * UINT64_C(0xBF58476D1CE4E5B9);
    value = (value ^ (value >> 27U)) * UINT64_C(0x94D049BB133111EB);
    *state += UINT64_C(0x9E3779B97F4A7C15);
    return value ^ (value >> 31U);
}

static uint32_t random_bounded(uint64_t *state, uint32_t bound)
{
    const uint64_t threshold =
        (UINT64_C(0) - (uint64_t)bound) % (uint64_t)bound;
    uint64_t value;

    do {
        value = random_next(state);
    } while (value < threshold);
    return (uint32_t)(value % bound);
}

static char random_base(uint64_t *state, dataset_kind dataset)
{
    static const char bases[] = "ACGT";

    if (dataset == DATASET_AT_BIASED) {
        uint32_t draw = random_bounded(state, 10U);
        if (draw < 4U) {
            return 'A';
        }
        if (draw < 8U) {
            return 'T';
        }
        return draw == 8U ? 'C' : 'G';
    }
    return bases[random_bounded(state, 4U)];
}

static int build_input(
    const case_info *info, char **text_out, char **pattern_out)
{
    char *text = malloc(info->text_length);
    char *pattern = malloc(info->pattern_length);
    uint64_t state = info->seed;
    size_t i;

    if (text == NULL || pattern == NULL) {
        fprintf(stderr, "input allocation failed\n");
        free(text);
        free(pattern);
        return 0;
    }

    switch (info->dataset) {
    case DATASET_UNIFORM:
    case DATASET_AT_BIASED:
        for (i = 0U; i < info->text_length; ++i) {
            text[i] = random_base(&state, info->dataset);
        }
        break;
    case DATASET_AT_REPEAT:
        for (i = 0U; i < info->text_length; ++i) {
            text[i] = i % 2U == 0U ? 'A' : 'T';
        }
        break;
    case DATASET_REPEAT_LAST_MISMATCH:
        memset(text, 'A', info->text_length);
        break;
    }

    if (info->dataset == DATASET_REPEAT_LAST_MISMATCH) {
        memset(pattern, 'A', info->pattern_length);
        pattern[info->pattern_length - 1U] = 'C';
    } else {
        size_t pattern_start =
            (info->text_length - info->pattern_length) / 2U;
        memcpy(pattern, text + pattern_start, info->pattern_length);
    }
    *text_out = text;
    *pattern_out = pattern;
    return 1;
}

static int prepare_case(
    const case_info *info, char **text, char **pattern,
    size_t *candidate_count, dna_search_result results[ALGORITHM_COUNT])
{
    size_t i;
    dna_search_status status;

    if (!build_input(info, text, pattern)) {
        return 0;
    }
    for (i = 0U; i < ALGORITHM_COUNT; ++i) {
        results[i].positions = NULL;
        results[i].count = 0U;
    }
    status = dna_search_prepare_inputs(
        *text, info->text_length, *pattern, info->pattern_length,
        &results[0], candidate_count);
    if (status != DNA_SEARCH_OK) {
        fprintf(stderr, "input preparation failed: %s\n",
                dna_search_status_string(status));
        return 0;
    }
    for (i = 1U; i < ALGORITHM_COUNT; ++i) {
        size_t ignored_candidate_count = 0U;
        status = dna_search_prepare_inputs(
            *text, info->text_length, *pattern, info->pattern_length,
            &results[i], &ignored_candidate_count);
        if (status != DNA_SEARCH_OK ||
            ignored_candidate_count != *candidate_count) {
            fprintf(stderr, "result preparation failed: %s\n",
                    dna_search_status_string(status));
            return 0;
        }
    }
    return 1;
}

static void release_case(
    char *text, char *pattern, dna_search_result results[ALGORITHM_COUNT])
{
    size_t i;

    for (i = 0U; i < ALGORITHM_COUNT; ++i) {
        dna_search_result_free(&results[i]);
    }
    free(text);
    free(pattern);
}

static int run_algorithm(
    const case_info *info, size_t candidate_count, size_t algorithm_index,
    const char *text, const char *pattern, dna_search_result *result,
    dna_search_stats *stats)
{
    dna_search_status status = dna_search_run_prepared(
        algorithms[algorithm_index], text, info->text_length,
        pattern, info->pattern_length, candidate_count,
        DNA_SEARCH_DEFAULT_RK_MODULUS, result, stats);

    if (status != DNA_SEARCH_OK) {
        fprintf(stderr, "%s run failed: %s\n",
                algorithm_names[algorithm_index],
                dna_search_status_string(status));
        return 0;
    }
    return 1;
}

static int verify_results(
    const case_info *info, size_t candidate_count,
    const char *text, const char *pattern,
    dna_search_result results[ALGORITHM_COUNT], size_t *match_count)
{
    size_t i;
    size_t j;

    /* This untimed full-result check is the single warm-up per algorithm. */
    for (i = 0U; i < ALGORITHM_COUNT; ++i) {
        if (!run_algorithm(info, candidate_count, i, text, pattern,
                           &results[i], NULL)) {
            return 0;
        }
    }
    *match_count = results[0].count;
    for (i = 1U; i < ALGORITHM_COUNT; ++i) {
        if (results[i].count != *match_count) {
            fprintf(stderr, "algorithm result counts differ\n");
            return 0;
        }
        for (j = 0U; j < *match_count; ++j) {
            if (results[i].positions[j] != results[0].positions[j]) {
                fprintf(stderr, "algorithm result positions differ\n");
                return 0;
            }
        }
    }
    return 1;
}

static int write_case_prefix(FILE *output, const case_info *info,
                             size_t match_count)
{
    return fprintf(output, "%s,%s,%zu,%zu,%" PRIu64 ",%zu",
                   info->experiment, dataset_names[info->dataset],
                   info->text_length, info->pattern_length,
                   info->seed, match_count) >= 0;
}

#ifndef DNA_BENCH_COUNTERS
static uint64_t elapsed_nanoseconds(
    const struct timespec *start, const struct timespec *end)
{
    int64_t seconds = (int64_t)end->tv_sec - (int64_t)start->tv_sec;
    int64_t nanoseconds = (int64_t)end->tv_nsec - (int64_t)start->tv_nsec;

    return (uint64_t)(seconds * INT64_C(1000000000) + nanoseconds);
}
#endif

static int run_case(
    FILE *output, const case_info *info)
{
    char *text = NULL;
    char *pattern = NULL;
    size_t candidate_count = 0U;
    size_t match_count = 0U;
    dna_search_result results[ALGORITHM_COUNT] = {
        {NULL, 0U}, {NULL, 0U}, {NULL, 0U}
    };
    int success = 0;

    if (!prepare_case(info, &text, &pattern, &candidate_count, results)) {
        release_case(text, pattern, results);
        return 0;
    }
    if (!verify_results(info, candidate_count, text, pattern,
                        results, &match_count)) {
        release_case(text, pattern, results);
        return 0;
    }

#ifdef DNA_BENCH_COUNTERS
    size_t algorithm_index;
    for (algorithm_index = 0U; algorithm_index < ALGORITHM_COUNT;
         ++algorithm_index) {
        dna_search_stats stats;
        if (!run_algorithm(info, candidate_count, algorithm_index,
                           text, pattern, &results[algorithm_index],
                           &stats) ||
            !write_case_prefix(output, info, match_count) ||
            fprintf(output,
                    ",%s,%" PRIu64 ",%" PRIu64 ",%" PRIu64 ",%" PRIu64
                    ",%" PRIu64 "\n",
                    algorithm_names[algorithm_index],
                    stats.text_pattern_comparisons,
                    stats.kmp_preprocessing_comparisons,
                    stats.hash_updates, stats.rk_verified_candidates,
                    stats.actual_matches) < 0) {
            release_case(text, pattern, results);
            return 0;
        }
    }
#else
    {
        size_t repetition;
        for (repetition = 0U; repetition < REPETITIONS; ++repetition) {
            size_t order_offset = repetition % ALGORITHM_COUNT;
            size_t order_index;
            for (order_index = 0U; order_index < ALGORITHM_COUNT;
                 ++order_index) {
                struct timespec start;
                struct timespec end;
                size_t current_algorithm =
                    (order_offset + order_index) % ALGORITHM_COUNT;
                uint64_t elapsed;

                if (clock_gettime(CLOCK_MONOTONIC, &start) != 0 ||
                    !run_algorithm(info, candidate_count, current_algorithm,
                                   text, pattern,
                                   &results[current_algorithm], NULL) ||
                    clock_gettime(CLOCK_MONOTONIC, &end) != 0) {
                    fprintf(stderr, "timed search failed\n");
                    release_case(text, pattern, results);
                    return 0;
                }
                elapsed = elapsed_nanoseconds(&start, &end);
                if (!write_case_prefix(output, info, match_count) ||
                    fprintf(output, ",%s,%zu,%zu,%" PRIu64 "\n",
                            algorithm_names[current_algorithm],
                            repetition + 1U, order_index + 1U, elapsed) < 0) {
                    release_case(text, pattern, results);
                    return 0;
                }
            }
        }
    }
#endif
    success = 1;
    release_case(text, pattern, results);
    return success;
}

static int run_experiment(FILE *output, const char *experiment,
                          int near_miss_only)
{
    size_t n_index;
    size_t m_index;
    size_t seed_index;
    dataset_kind dataset;
    const dataset_kind standard_datasets[] = {
        DATASET_UNIFORM, DATASET_AT_BIASED, DATASET_AT_REPEAT
    };
    const size_t standard_dataset_count =
        sizeof(standard_datasets) / sizeof(standard_datasets[0]);

    for (n_index = 0U;
         n_index < sizeof(text_lengths) / sizeof(text_lengths[0]);
         ++n_index) {
        for (m_index = 0U;
             m_index < sizeof(pattern_lengths) / sizeof(pattern_lengths[0]);
             ++m_index) {
            size_t dataset_index;
            size_t dataset_count = near_miss_only ? 1U : standard_dataset_count;
            for (dataset_index = 0U; dataset_index < dataset_count;
                 ++dataset_index) {
                dataset = near_miss_only
                    ? DATASET_REPEAT_LAST_MISMATCH
                    : standard_datasets[dataset_index];
                for (seed_index = 0U; seed_index < SEED_COUNT; ++seed_index) {
                    case_info info = {
                        experiment, dataset, text_lengths[n_index],
                        pattern_lengths[m_index], seed_index, seeds[seed_index]
                    };
                    if (!run_case(output, &info)) {
                        return 0;
                    }
                }
            }
        }
    }
    return 1;
}

int main(int argc, char **argv)
{
    FILE *output;
    int success;
    int near_miss_only;
    const char *experiment;

    if (argc != 3 ||
        (strcmp(argv[2], "basic") != 0 &&
         strcmp(argv[2], "near_miss") != 0)) {
        fprintf(stderr, "Usage: %s <output.csv> <basic|near_miss>\n",
                argv[0]);
        return EXIT_FAILURE;
    }
    near_miss_only = strcmp(argv[2], "near_miss") == 0;
    experiment = near_miss_only ? "near_miss" : "basic";
    output = fopen(argv[1], "w");
    if (output == NULL) {
        perror(argv[1]);
        return EXIT_FAILURE;
    }
#ifdef DNA_BENCH_COUNTERS
    if (fprintf(output,
                "experiment,dataset,text_length,pattern_length,seed,"
                "match_count,algorithm,text_pattern_comparisons,"
                "kmp_preprocessing_comparisons,hash_updates,"
                "rk_verified_candidates,actual_matches\n") < 0) {
        fclose(output);
        return EXIT_FAILURE;
    }
#else
    if (fprintf(output,
                "experiment,dataset,text_length,pattern_length,seed,"
                "match_count,algorithm,repetition,order_position,elapsed_ns\n") < 0) {
        fclose(output);
        return EXIT_FAILURE;
    }
#endif

    success = run_experiment(output, experiment, near_miss_only);
    if (fclose(output) != 0) {
        perror("closing output");
        return EXIT_FAILURE;
    }
    if (!success) {
        return EXIT_FAILURE;
    }
    return EXIT_SUCCESS;
}

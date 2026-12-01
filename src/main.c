#include "dna_search.h"

#include <stdio.h>
#include <string.h>

typedef dna_search_status (*search_function)(
    const char *, size_t, const char *, size_t,
    dna_search_result *, dna_search_stats *);

static void print_usage(const char *program)
{
    fprintf(stderr, "Usage: %s <naive|kmp|rk> <DNA_TEXT> <PATTERN>\n",
            program);
}

int main(int argc, char **argv)
{
    search_function search;
    dna_search_result result = {NULL, 0U};
    dna_search_status status;
    size_t i;

    if (argc != 4) {
        print_usage(argv[0]);
        return 2;
    }

    if (strcmp(argv[1], "naive") == 0) {
        search = dna_search_naive;
    } else if (strcmp(argv[1], "kmp") == 0) {
        search = dna_search_kmp;
    } else if (strcmp(argv[1], "rk") == 0) {
        search = dna_search_rabin_karp;
    } else {
        print_usage(argv[0]);
        return 2;
    }

    status = search(argv[2], strlen(argv[2]), argv[3], strlen(argv[3]),
                    &result, NULL);
    if (status != DNA_SEARCH_OK) {
        fprintf(stderr, "Search failed: %s\n", dna_search_status_string(status));
        dna_search_result_free(&result);
        return 1;
    }

    putchar('[');
    for (i = 0U; i < result.count; ++i) {
        printf("%s%zu", i == 0U ? "" : ", ", result.positions[i]);
    }
    puts("]");
    dna_search_result_free(&result);
    return 0;
}

CC ?= cc
CPPFLAGS ?= -Iinclude
CFLAGS ?= -O2
WARNINGS = -Wall -Wextra -Wpedantic
STANDARD = -std=c17
BUILD_DIR = build
LIB_SOURCE = src/dna_search.c
CLI_SOURCE = src/main.c
TEST_SOURCE = tests/test_search.c
BENCH_SOURCE = bench/benchmark.c
BENCH_FLAGS = -O2
BENCH_CPPFLAGS = $(CPPFLAGS) -Isrc -D_POSIX_C_SOURCE=200809L

.PHONY: all test sanitize benchmark-tools experiment clean

all: $(BUILD_DIR)/dna-search

$(BUILD_DIR):
	mkdir -p $(BUILD_DIR)

$(BUILD_DIR)/dna-search: $(LIB_SOURCE) $(CLI_SOURCE) include/dna_search.h | $(BUILD_DIR)
	$(CC) $(CPPFLAGS) $(STANDARD) $(WARNINGS) $(CFLAGS) $(LIB_SOURCE) $(CLI_SOURCE) -o $@

$(BUILD_DIR)/test-search: $(LIB_SOURCE) $(TEST_SOURCE) include/dna_search.h src/dna_search_internal.h | $(BUILD_DIR)
	$(CC) $(CPPFLAGS) $(STANDARD) $(WARNINGS) $(CFLAGS) -DDNA_SEARCH_COUNT_OPS $(LIB_SOURCE) $(TEST_SOURCE) -o $@

test: $(BUILD_DIR)/test-search
	./$(BUILD_DIR)/test-search

$(BUILD_DIR)/test-search-sanitize: $(LIB_SOURCE) $(TEST_SOURCE) include/dna_search.h src/dna_search_internal.h | $(BUILD_DIR)
	$(CC) $(CPPFLAGS) $(STANDARD) $(WARNINGS) -O1 -g -DDNA_SEARCH_COUNT_OPS \
		-fsanitize=address,undefined -fno-omit-frame-pointer \
		$(LIB_SOURCE) $(TEST_SOURCE) -o $@

sanitize: $(BUILD_DIR)/test-search-sanitize
	ASAN_OPTIONS=detect_leaks=1 ./$(BUILD_DIR)/test-search-sanitize

$(BUILD_DIR)/benchmark-time: $(LIB_SOURCE) $(BENCH_SOURCE) include/dna_search.h src/dna_search_internal.h | $(BUILD_DIR)
	$(CC) $(BENCH_CPPFLAGS) $(STANDARD) $(WARNINGS) $(BENCH_FLAGS) \
		$(LIB_SOURCE) $(BENCH_SOURCE) -o $@

$(BUILD_DIR)/benchmark-count: $(LIB_SOURCE) $(BENCH_SOURCE) include/dna_search.h src/dna_search_internal.h | $(BUILD_DIR)
	$(CC) $(BENCH_CPPFLAGS) $(STANDARD) $(WARNINGS) $(BENCH_FLAGS) \
		-DDNA_SEARCH_COUNT_OPS -DDNA_BENCH_COUNTERS \
		$(LIB_SOURCE) $(BENCH_SOURCE) -o $@

benchmark-tools: $(BUILD_DIR)/benchmark-time $(BUILD_DIR)/benchmark-count

experiment: benchmark-tools
	mkdir -p results
	printf 'UTC start: %s\n' "$$(date -u +%Y-%m-%dT%H:%M:%SZ)" > results/environment.txt
	printf 'OS: ' >> results/environment.txt
	uname -a >> results/environment.txt
	printf 'CPU: ' >> results/environment.txt
	grep -m1 'model name' /proc/cpuinfo | cut -d: -f2- >> results/environment.txt
	printf 'Compiler: ' >> results/environment.txt
	$(CC) --version | sed -n '1p' >> results/environment.txt
	printf 'Compiler target: ' >> results/environment.txt
	$(CC) -dumpmachine >> results/environment.txt
	printf 'C standard: %s\nOptimization and warnings: %s %s\n' \
		'$(STANDARD)' '$(BENCH_FLAGS)' '$(WARNINGS)' >> results/environment.txt
	printf 'Timing counter instrumentation: disabled\n' >> results/environment.txt
	printf 'Counter build: -DDNA_SEARCH_COUNT_OPS -DDNA_BENCH_COUNTERS\n' >> results/environment.txt
	printf 'Reproduction command: make experiment\n' >> results/environment.txt
	printf 'Summarizer: ' >> results/environment.txt
	python3 --version >> results/environment.txt
	printf 'Seeds: 20261201, 20261213, 20261229, 20270107, 20270119\n' >> results/environment.txt
	printf 'Basic timing rows: 4050; separate near-miss timing rows: 1350\n' >> results/environment.txt
	printf 'Each repeated AT / near-miss sequence is identical across the five seed labels.\n' >> results/environment.txt
	printf 'Measurement: preprocessing and search; excludes validation, input generation, result allocation, CSV output, and correctness checks; result-position writes remain timed.\n' >> results/environment.txt
	./$(BUILD_DIR)/benchmark-time results/raw_timings.csv basic
	./$(BUILD_DIR)/benchmark-time results/near_miss_timings.csv near_miss
	./$(BUILD_DIR)/benchmark-count results/operation_counts.csv basic
	./$(BUILD_DIR)/benchmark-count results/near_miss_operation_counts.csv near_miss
	python3 bench/summarize.py results
	printf 'UTC completion: %s\n' "$$(date -u +%Y-%m-%dT%H:%M:%SZ)" >> results/environment.txt

clean:
	rm -rf $(BUILD_DIR)

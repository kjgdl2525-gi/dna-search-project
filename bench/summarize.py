#!/usr/bin/env python3
import csv
import math
import statistics
import sys
from collections import defaultdict
from pathlib import Path
from xml.sax.saxutils import escape

ALGORITHMS = {
    "naive": "#1f77b4",
    "kmp": "#ff7f0e",
    "rabin_karp": "#2ca02c",
}
DATASETS = (
    ("uniform", "Uniform random DNA"),
    ("at_biased", "A/T-biased DNA (80%)"),
    ("at_repeat", "Repeated AT"),
    ("repeat_last_mismatch", "Near-miss: final character differs"),
)
SUMMARY_FIELDS = (
    "experiment",
    "dataset",
    "text_length",
    "pattern_length",
    "seed",
    "algorithm",
    "match_count",
    "input_median_ns",
    "seed_median_min_ns",
    "seed_median_max_ns",
    "seed_median_range_ns",
    "text_pattern_comparisons",
    "kmp_preprocessing_comparisons",
    "character_comparisons",
    "hash_updates",
    "rk_verified_candidates",
    "actual_matches",
)


def read_csv(path):
    with path.open(newline="", encoding="utf-8") as source:
        return list(csv.DictReader(source))


def write_csv(path, fields, rows):
    with path.open("w", newline="", encoding="utf-8") as target:
        writer = csv.DictWriter(target, fieldnames=fields, lineterminator="\n")
        writer.writeheader()
        writer.writerows(rows)


def svg_text(x, y, value, size=12, anchor="middle", weight="normal"):
    return (
        f'<text x="{x:.1f}" y="{y:.1f}" font-size="{size}" '
        f'text-anchor="{anchor}" font-weight="{weight}">{escape(str(value))}</text>'
    )


def make_chart(path, rows, value_field, title, y_label, scale_factor=1.0):
    width, height = 1400, 960
    panel_width, panel_height = 650, 400
    left_positions = (78, 745)
    top_positions = (76, 526)
    categories = [
        (n, m)
        for n in (10000, 100000, 1000000)
        for m in (5, 20, 100)
    ]
    svg = [
        f'<svg xmlns="http://www.w3.org/2000/svg" width="{width}" height="{height}" '
        f'viewBox="0 0 {width} {height}">',
        '<rect width="100%" height="100%" fill="white"/>',
        svg_text(width / 2, 30, title, 20, weight="bold"),
    ]
    for legend_index, (algorithm, color) in enumerate(ALGORITHMS.items()):
        x = 515 + legend_index * 155
        svg.append(
            f'<line x1="{x}" y1="50" x2="{x + 25}" y2="50" '
            f'stroke="{color}" stroke-width="3"/>'
        )
        svg.append(svg_text(x + 32, 54, algorithm, 12, anchor="start"))

    for panel_index, (dataset, panel_title) in enumerate(DATASETS):
        x0 = left_positions[panel_index % 2]
        y0 = top_positions[panel_index // 2]
        plot_left, plot_top = x0 + 62, y0 + 42
        plot_width, plot_height = panel_width - 90, panel_height - 105
        panel_rows = [row for row in rows if row["dataset"] == dataset]
        series = {}
        values = []
        for algorithm in ALGORITHMS:
            groups = defaultdict(list)
            for row in panel_rows:
                if row["algorithm"] == algorithm:
                    key = (int(row["text_length"]), int(row["pattern_length"]))
                    groups[key].append(float(row[value_field]) / scale_factor)
            series[algorithm] = {
                category: statistics.median(groups[category])
                for category in categories
                if category in groups
            }
            values.extend(series[algorithm].values())

        positive_values = [value for value in values if value > 0]
        if positive_values:
            lower = math.floor(math.log10(min(positive_values)))
            upper = math.ceil(math.log10(max(positive_values)))
            if lower == upper:
                lower -= 1
                upper += 1
        else:
            lower, upper = 0, 1
        svg.append(
            f'<rect x="{x0}" y="{y0}" width="{panel_width}" height="{panel_height}" '
            'fill="none" stroke="#bbbbbb"/>'
        )
        svg.append(svg_text(x0 + panel_width / 2, y0 + 23, panel_title, 15, weight="bold"))
        for decade in range(lower, upper + 1):
            y = plot_top + (upper - decade) * plot_height / (upper - lower)
            svg.append(
                f'<line x1="{plot_left}" y1="{y:.1f}" '
                f'x2="{plot_left + plot_width}" y2="{y:.1f}" stroke="#dddddd"/>'
            )
            svg.append(svg_text(plot_left - 8, y + 4, f"10^{decade}", 10, anchor="end"))
        svg.append(
            f'<line x1="{plot_left}" y1="{plot_top}" '
            f'x2="{plot_left}" y2="{plot_top + plot_height}" stroke="#333"/>'
        )
        svg.append(
            f'<line x1="{plot_left}" y1="{plot_top + plot_height}" '
            f'x2="{plot_left + plot_width}" y2="{plot_top + plot_height}" stroke="#333"/>'
        )

        for index, category in enumerate(categories):
            x = plot_left + index * plot_width / (len(categories) - 1)
            n, m = category
            label = f"{n // 1000}k/{m}"
            svg.append(svg_text(x, plot_top + plot_height + 18, label, 9))

        for algorithm, color in ALGORITHMS.items():
            segment = []

            def flush_segment():
                if len(segment) > 1:
                    point_text = " ".join(
                        f"{point_x:.1f},{point_y:.1f}"
                        for point_x, point_y in segment
                    )
                    svg.append(
                        f'<polyline points="{point_text}" fill="none" '
                        f'stroke="{color}" stroke-width="2"/>'
                    )
                for point_x, point_y in segment:
                    svg.append(
                        f'<circle cx="{point_x:.1f}" cy="{point_y:.1f}" '
                        f'r="3.5" fill="{color}"/>'
                    )
                segment.clear()

            for index, category in enumerate(categories):
                if category not in series[algorithm]:
                    flush_segment()
                    continue
                value = series[algorithm][category]
                x = plot_left + index * plot_width / (len(categories) - 1)
                if value == 0:
                    flush_segment()
                    y = plot_top + plot_height
                    svg.append(
                        f'<circle cx="{x:.1f}" cy="{y:.1f}" r="3.5" '
                        f'fill="{color}"/>'
                    )
                    svg.append(
                        f'<text x="{x:.1f}" y="{y - 7:.1f}" font-size="8" '
                        f'text-anchor="middle" fill="{color}">'
                        "0 comparisons</text>"
                    )
                else:
                    y = plot_top + (upper - math.log10(value)) * plot_height / (upper - lower)
                    segment.append((x, y))
            flush_segment()

        svg.append(
            f'<text x="{x0 + 15}" y="{y0 + panel_height / 2}" '
            f'transform="rotate(-90 {x0 + 15} {y0 + panel_height / 2})" '
            f'font-size="11" text-anchor="middle">{escape(y_label)}</text>'
        )
    svg.append(
        svg_text(width / 2, 950,
                 "x-axis: n/m = text length / pattern length (n shown in thousands)",
                 12)
    )
    svg.append("</svg>")
    path.write_text("\n".join(svg), encoding="utf-8")


def generate_graphs(output_dir, summary):
    make_chart(output_dir / "runtime.svg", summary, "input_median_ns",
               "Median runtime by dataset, text length, and pattern length",
               "median runtime (ms)", 1_000_000.0)
    make_chart(output_dir / "character_comparisons.svg", summary,
               "character_comparisons",
               "Character comparisons (counter build; includes KMP preprocessing)",
               "character comparisons", 1.0)


def main(output_dir):
    basic_raw = read_csv(output_dir / "raw_timings.csv")
    near_miss_raw = read_csv(output_dir / "near_miss_timings.csv")
    basic_counts = read_csv(output_dir / "operation_counts.csv")
    near_miss_counts = read_csv(output_dir / "near_miss_operation_counts.csv")
    expected_lengths = (
        (len(basic_raw), 4050, "basic timing"),
        (len(near_miss_raw), 1350, "near-miss timing"),
        (len(basic_counts), 405, "basic counter"),
        (len(near_miss_counts), 135, "near-miss counter"),
    )
    for actual, expected, description in expected_lengths:
        if actual != expected:
            raise ValueError(f"expected {expected} {description} rows, got {actual}")
    raw_rows = basic_raw + near_miss_raw
    count_rows = basic_counts + near_miss_counts

    time_groups = defaultdict(list)
    execution_orders = defaultdict(list)
    for row in raw_rows:
        key = (
            row["experiment"],
            row["dataset"],
            int(row["text_length"]),
            int(row["pattern_length"]),
            int(row["seed"]),
            row["algorithm"],
        )
        time_groups[key].append(int(row["elapsed_ns"]))
        order_key = key[:5] + (int(row["repetition"]),)
        execution_orders[order_key].append(
            (int(row["order_position"]), row["algorithm"])
        )

    if any(len(values) != 10 for values in time_groups.values()):
        raise ValueError("each input/algorithm must have exactly ten timed runs")
    for key, order in execution_orders.items():
        experiment, dataset, text_length, pattern_length, seed, repetition = key
        order.sort()
        expected = ("naive", "kmp", "rabin_karp")
        offset = (repetition - 1) % len(expected)
        expected = expected[offset:] + expected[:offset]
        if tuple(algorithm for _, algorithm in order) != expected:
            raise ValueError(
                "algorithm execution order did not rotate as specified for "
                f"{experiment}/{dataset}/{text_length}/{pattern_length}/{seed}/{repetition}"
            )

    counters = {}
    for row in count_rows:
        key = (
            row["experiment"],
            row["dataset"],
            int(row["text_length"]),
            int(row["pattern_length"]),
            int(row["seed"]),
            row["algorithm"],
        )
        counters[key] = row
    if len(counters) != len(time_groups):
        raise ValueError("timing and counter input sets differ")

    input_medians = {
        key: statistics.median(values) for key, values in time_groups.items()
    }
    seed_groups = defaultdict(list)
    for key, median in input_medians.items():
        seed_groups[key[:4] + (key[5],)].append(median)

    summary = []
    for key in sorted(input_medians):
        experiment, dataset, text_length, pattern_length, seed, algorithm = key
        counter = counters[key]
        match_count = int(counter["match_count"])
        actual_matches = int(counter["actual_matches"])
        if match_count != actual_matches:
            raise ValueError(f"match counter mismatch for {key}")
        values = seed_groups[key[:4] + (key[5],)]
        text_comparisons = int(counter["text_pattern_comparisons"])
        preprocessing_comparisons = int(counter["kmp_preprocessing_comparisons"])
        summary.append(
            {
                "experiment": experiment,
                "dataset": dataset,
                "text_length": text_length,
                "pattern_length": pattern_length,
                "seed": seed,
                "algorithm": algorithm,
                "match_count": match_count,
                "input_median_ns": input_medians[key],
                "seed_median_min_ns": min(values),
                "seed_median_max_ns": max(values),
                "seed_median_range_ns": max(values) - min(values),
                "text_pattern_comparisons": text_comparisons,
                "kmp_preprocessing_comparisons": preprocessing_comparisons,
                "character_comparisons":
                    text_comparisons + preprocessing_comparisons,
                "hash_updates": int(counter["hash_updates"]),
                "rk_verified_candidates": int(counter["rk_verified_candidates"]),
                "actual_matches": actual_matches,
            }
        )

    write_csv(output_dir / "summary.csv", SUMMARY_FIELDS, summary)
    generate_graphs(output_dir, summary)
    print(
        f"Wrote {len(summary)} input/algorithm summary rows, "
        "runtime.svg, and character_comparisons.svg."
    )


if __name__ == "__main__":
    if len(sys.argv) == 3 and sys.argv[1] == "--graphs-only":
        results_dir = Path(sys.argv[2])
        generate_graphs(results_dir, read_csv(results_dir / "summary.csv"))
    elif len(sys.argv) == 2:
        main(Path(sys.argv[1]))
    else:
        raise SystemExit(
            f"Usage: {sys.argv[0]} [--graphs-only] <results-directory>"
        )

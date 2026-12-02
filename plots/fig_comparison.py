"""All six methods on identical inputs, from scripts/comparison_sweep.sh.

comparison_time.png      wall time against N for sequential brute force,
                         sequential MAXIMA2 and the four MPI programs at P = 8.
comparison_scaling.png   wall time against P for the MPI programs, with both
                         sequential times as horizontal lines.
comparison_phases.png    where the wall time of each MPI program goes at P = 8,
                         for every input.
comparison_phases_by_p.png
                         the same phases in milliseconds against P: the parts
                         that do not shrink with more processes.
comparison_work.png      sequential brute force against the number of point
                         comparisons it must make, N times the number of maxima.
"""

import matplotlib.pyplot as plt
import numpy as np
import pandas as pd
from matplotlib.ticker import FuncFormatter, LogLocator, NullFormatter

from common import (
    CATEGORICAL,
    CATEGORICAL_8,
    DATA_DIR,
    DC_PHASES,
    PHASES,
    TEXT_SECONDARY,
    format_count,
    load_timing_file,
    require,
    save,
    style,
)

COMPARISON_DIR = DATA_DIR / "comparison"
SEQUENTIAL_CSV = COMPARISON_DIR / "sequential.csv"
PARALLEL_P = 8

METHODS = {
    "brute_force": ("sequential brute force", CATEGORICAL[1], (0, (5, 3)), "s"),
    "maxima2": ("sequential MAXIMA2", CATEGORICAL[0], (0, (5, 3)), "o"),
    "marry": ("marry-go-round (MPI brute force)", CATEGORICAL[2], "-", "^"),
    "tree": ("DnC tree (1)", CATEGORICAL[3], "-", "D"),
    "allgather": ("DnC all-gather (2)", CATEGORICAL[4], "-", "v"),
    "rotation": ("DnC rotation (3)", CATEGORICAL[6], "-", "P"),
}
PARALLEL = {
    "marry": ("mpi_marry_go_round_timing.csv", [key for key, _ in PHASES]),
    "tree": ("mpi_dnc_tree_timing.csv", [key for key, _ in DC_PHASES]),
    "allgather": ("mpi_dnc_allgather_timing.csv", [key for key, _ in DC_PHASES]),
    "rotation": ("mpi_dnc_rotation_timing.csv", [key for key, _ in DC_PHASES]),
}

# One set of phase names for both kinds of program: the local step is brute
# force in the marry-go-round and MAXIMA2 in the other three, the combining step
# is the cross-filter or FILTER.
PHASE_GROUPS = [
    ("sort", "sort on rank 0", ["sort"]),
    ("scatter", "scatter", ["scatter"]),
    ("local", "local maxima", ["local"]),
    ("combine", "combine (cross-filter / FILTER)", ["crossfilter", "filter"]),
    ("communication", "exchange", ["communication"]),
    ("barrier", "barrier wait", ["barrier"]),
    ("gather", "gather", ["gather"]),
    ("other", "buffer copies", ["other"]),
]
PHASE_GROUP_COLOR = dict(zip([key for key, _, _ in PHASE_GROUPS], CATEGORICAL_8))


def load():
    require(SEQUENTIAL_CSV, *[COMPARISON_DIR / name for name, _ in PARALLEL.values()])
    sequential = pd.read_csv(SEQUENTIAL_CSV)
    parallel = {}

    for method, (name, keys) in PARALLEL.items():
        frame = load_timing_file(COMPARISON_DIR / name, keys)

        for group, _, members in PHASE_GROUPS:
            present = [member for member in members if member in frame.columns]
            frame[f"phase_{group}"] = frame[present].sum(axis=1) if present else 0.0

        parallel[method] = frame

    return sequential, parallel


def millisecond_axis(axis):
    """Log y axis in plain milliseconds, labelled at the decades, or at 1, 2
    and 5 times the decades when the data spans less than three of them. Call it
    after plotting, so that the data range is known."""
    axis.set_yscale("log")
    low, high = axis.get_ylim()
    subs = (1.0,) if high / low > 1000 else (1.0, 2.0, 5.0)
    axis.yaxis.set_major_locator(LogLocator(base=10, subs=subs))
    axis.yaxis.set_major_formatter(FuncFormatter(lambda value, _: f"{value:,.0f}" if value >= 1 else f"{value:g}"))
    axis.yaxis.set_minor_locator(LogLocator(base=10, subs=np.arange(2, 10)))
    axis.yaxis.set_minor_formatter(NullFormatter())


def sequential_time(sequential, algorithm, d, n):
    rows = sequential[(sequential.algorithm == algorithm) & (sequential.dimensions == d) & (sequential.num_points == n)]

    return float(rows.median_ms.iloc[-1]) if not rows.empty else np.nan


def parallel_time(parallel, method, d, n, p):
    frame = parallel[method]
    rows = frame[(frame.dimensions == d) & (frame.num_points == n) & (frame.num_processes == p)]

    return float(rows.total.iloc[0]) if not rows.empty else np.nan


def configurations(sequential):
    return sorted({(int(d), int(n)) for d, n in zip(sequential.dimensions, sequential.num_points)})


def time_against_n(sequential, parallel):
    configs = configurations(sequential)
    dims = sorted({d for d, _ in configs})
    sizes = sorted({n for _, n in configs})

    figure, axes = plt.subplots(1, len(dims), figsize=(5.2 * len(dims), 4.4), squeeze=False, sharey=True)

    for axis, d in zip(axes[0], dims):
        for method, (label, color, linestyle, marker) in METHODS.items():
            if method in PARALLEL:
                times = [parallel_time(parallel, method, d, n, PARALLEL_P) for n in sizes]
                label = f"{label}, P = {PARALLEL_P}"
            else:
                times = [sequential_time(sequential, method, d, n) for n in sizes]

            axis.plot(sizes, times, ls=linestyle, marker=marker, color=color, label=label, markersize=6)

        axis.set_xscale("log")
        axis.set_xticks(sizes)
        axis.set_xticklabels([format_count(n) for n in sizes])
        axis.xaxis.set_minor_locator(plt.NullLocator())
        millisecond_axis(axis)
        axis.set_title(f"{d}D, uniform data")
        axis.set_xlabel("points N")

    axes[0, 0].set_ylabel("wall time (ms)")
    handles, labels = axes[0, 0].get_legend_handles_labels()
    figure.legend(handles, labels, loc="upper center", ncol=3, bbox_to_anchor=(0.5, 1.1))
    figure.text(
        0.5,
        -0.03,
        "Median of the repetitions, all measured in one session on the same inputs. "
        "Dashed: one core; solid: MPI with 8 processes on one machine.",
        ha="center",
        color=TEXT_SECONDARY,
        fontsize=8,
    )
    figure.tight_layout()
    save(figure, "comparison_time.png")


def scaling(sequential, parallel):
    configs = configurations(sequential)
    dims = sorted({d for d, _ in configs})
    sizes = sorted({n for _, n in configs})
    counts = sorted({int(p) for frame in parallel.values() for p in frame.num_processes})

    figure, axes = plt.subplots(len(dims), len(sizes), figsize=(4.0 * len(sizes), 3.4 * len(dims)), squeeze=False, sharex=True)

    for row, d in enumerate(dims):
        for column, n in enumerate(sizes):
            axis = axes[row, column]

            for method in PARALLEL:
                frame = parallel[method]
                data = frame[(frame.dimensions == d) & (frame.num_points == n)].sort_values("num_processes")

                if data.empty:
                    continue

                label, color, linestyle, marker = METHODS[method]
                axis.plot(data.num_processes, data.total, ls=linestyle, marker=marker, color=color, label=label)

            for algorithm in ("maxima2", "brute_force"):
                label, color, linestyle, _ = METHODS[algorithm]
                axis.axhline(sequential_time(sequential, algorithm, d, n), color=color, ls=linestyle, lw=1.1, label=label)

            millisecond_axis(axis)
            axis.set_xticks(counts)
            axis.set_title(f"{d}D, N = {format_count(n)}")

            if row == len(dims) - 1:
                axis.set_xlabel("processes P")

            if column == 0:
                axis.set_ylabel("wall time (ms)")

    handles, labels = axes[0, 0].get_legend_handles_labels()
    figure.legend(handles, labels, loc="upper center", ncol=3, bbox_to_anchor=(0.5, 1.07))
    figure.text(
        0.5,
        -0.02,
        "Horizontal lines: the two sequential programs on one core. "
        "On a million points the marry-go-round was run only at P = 8 and 10.",
        ha="center",
        color=TEXT_SECONDARY,
        fontsize=8,
    )
    figure.tight_layout()
    save(figure, "comparison_scaling.png")


def stacked(axis, positions, frame, width=0.7, shares=False):
    bottom = np.zeros(len(frame))
    totals = frame[[f"phase_{key}" for key, _, _ in PHASE_GROUPS]].sum(axis=1).values

    for key, label, _ in PHASE_GROUPS:
        values = frame[f"phase_{key}"].values

        if shares:
            values = values / totals * 100

        axis.bar(positions, values, width, bottom=bottom, color=PHASE_GROUP_COLOR[key], label=label, edgecolor="white", linewidth=0.6)
        bottom += values


def phases_at_p(sequential, parallel):
    configs = configurations(sequential)
    dims = sorted({d for d, _ in configs})
    sizes = sorted({n for _, n in configs})
    methods = list(PARALLEL)

    figure, axes = plt.subplots(len(dims), len(sizes), figsize=(3.3 * len(sizes), 3.4 * len(dims)), squeeze=False, sharey=True)

    for row, d in enumerate(dims):
        for column, n in enumerate(sizes):
            axis = axes[row, column]
            rows = []

            for method in methods:
                frame = parallel[method]
                match = frame[(frame.dimensions == d) & (frame.num_points == n) & (frame.num_processes == PARALLEL_P)]
                rows.append(match.iloc[0] if not match.empty else None)

            present = [(i, r) for i, r in enumerate(rows) if r is not None]
            frame = pd.DataFrame([r for _, r in present])
            positions = np.array([i for i, _ in present])
            stacked(axis, positions, frame, shares=True)

            for position, (_, r) in zip(positions, present):
                axis.text(position, 102, f"{r.total:,.0f} ms" if r.total >= 10 else f"{r.total:.1f} ms", ha="center", va="bottom", fontsize=7)

            axis.set_xticks(range(len(methods)))
            axis.set_xticklabels(["marry-go-\nround", "tree (1)", "all-\ngather (2)", "rotation\n(3)"], fontsize=7)
            axis.set_xlim(-0.6, len(methods) - 0.4)
            axis.set_ylim(0, 112)
            axis.set_yticks([0, 25, 50, 75, 100])
            axis.grid(axis="x", visible=False)
            axis.set_title(f"{d}D, N = {format_count(n)}", pad=12)

            if column == 0:
                axis.set_ylabel("share of wall time (%)")

    handles, labels = axes[0, 0].get_legend_handles_labels()
    figure.legend(handles, labels, loc="lower center", ncol=4, bbox_to_anchor=(0.5, -0.07), fontsize=7.5)
    figure.text(
        0.5,
        1.0,
        f"P = {PARALLEL_P}; the figure above each bar is the wall time of the run shown (the median of the repetitions).",
        ha="center",
        color=TEXT_SECONDARY,
        fontsize=8,
    )
    figure.tight_layout()
    save(figure, "comparison_phases.png")


def phases_against_p(parallel):
    panels = []

    for d in sorted({int(d) for d in parallel["tree"].dimensions}):
        panels.append([("marry", d, 100000), ("tree", d, 1000000), ("allgather", d, 1000000), ("rotation", d, 1000000)])

    figure, axes = plt.subplots(len(panels), 4, figsize=(15, 3.5 * len(panels)), squeeze=False)

    for row, panel_row in enumerate(panels):
        for column, (method, d, n) in enumerate(panel_row):
            axis = axes[row, column]
            frame = parallel[method]
            data = frame[(frame.dimensions == d) & (frame.num_points == n)].sort_values("num_processes")

            if data.empty:
                axis.set_visible(False)
                continue

            positions = np.arange(len(data))
            scale = 1000.0 if data.total.max() > 2000 else 1.0
            scaled = data.copy()

            for key, _, _ in PHASE_GROUPS:
                scaled[f"phase_{key}"] = data[f"phase_{key}"] / scale

            stacked(axis, positions, scaled)
            axis.set_xticks(positions)
            axis.set_xticklabels(data.num_processes.astype(int))
            axis.grid(axis="x", visible=False)
            axis.set_xlabel("processes P")
            axis.set_ylabel("wall time (s)" if scale > 1 else "wall time (ms)")
            axis.set_title(f"{METHODS[method][0]}\n{d}D, N = {format_count(n)}", fontsize=9)

    handles, labels = axes[0, 0].get_legend_handles_labels()
    figure.legend(handles, labels, loc="lower center", ncol=4, bbox_to_anchor=(0.5, -0.06), fontsize=7.5)
    figure.tight_layout()
    save(figure, "comparison_phases_by_p.png")


def brute_force_work(sequential):
    data = sequential[sequential.algorithm == "brute_force"].copy()
    data["pairs"] = data.num_points.astype(float) * data.maxima.astype(float)

    figure, axis = plt.subplots(figsize=(5.6, 4.2))

    for d, rows in data.groupby("dimensions"):
        color = CATEGORICAL[0] if d == data.dimensions.min() else CATEGORICAL[1]
        axis.plot(rows.pairs, rows.median_ms, ls="none", marker="o", markersize=7, color=color, label=f"{d}D")

        left = d == data.dimensions.min()

        for _, r in rows.iterrows():
            axis.annotate(
                f"{d}D, N = {format_count(r.num_points)}",
                (r.pairs, r.median_ms),
                xytext=(-8, 6) if left else (8, -10),
                ha="right" if left else "left",
                textcoords="offset points",
                fontsize=7,
                color=TEXT_SECONDARY,
            )

    reference = data.pairs.values
    rate = np.median(data.median_ms.values / reference)
    line = np.array([reference.min() / 2, reference.max() * 2])
    axis.plot(line, line * rate, color=TEXT_SECONDARY, lw=0.9, ls=":", label=f"{rate * 1e6:.1f} ns per point and maximum")

    axis.set_xscale("log")
    millisecond_axis(axis)
    axis.set_xlabel("N x number of maxima")
    axis.set_ylabel("sequential brute force (ms)")
    axis.legend()
    figure.tight_layout()
    save(figure, "comparison_work.png")


def main():
    style()
    sequential, parallel = load()

    time_against_n(sequential, parallel)
    scaling(sequential, parallel)
    phases_at_p(sequential, parallel)
    phases_against_p(parallel)
    brute_force_work(sequential)

    for d, n in configurations(sequential):
        line = [f"{d}D N={format_count(n)}:"]

        for algorithm in ("brute_force", "maxima2"):
            line.append(f"{algorithm} {sequential_time(sequential, algorithm, d, n):.1f}")

        for method in PARALLEL:
            frame = parallel[method]
            rows = frame[(frame.dimensions == d) & (frame.num_points == n)]

            if rows.empty:
                continue

            best = rows.loc[rows.total.idxmin()]
            line.append(f"{method} P8 {parallel_time(parallel, method, d, n, PARALLEL_P):.1f} best P={int(best.num_processes)} {best.total:.1f}")

        print("  ".join(line))


if __name__ == "__main__":
    main()

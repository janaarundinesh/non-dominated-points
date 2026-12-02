"""The three distributed versions of MAXIMA2 (DnC tree, all-gather and
rotation) against the sequential algorithm and the marry-go-round.

mpi_dnc_scaling.png     wall time against P for 5D and 10D at 10^4, 10^5 and
                        10^6 points: the three distributed versions, the
                        marry-go-round where it was measured, and the
                        sequential MAXIMA2 as the line to beat.
mpi_dnc_speedup.png     speed-up over the sequential MAXIMA2, which is the
                        honest baseline: a parallel program has to beat the
                        best sequential one, not its own one-process run.
mpi_dnc_phases.png      where the wall time of each version goes.
mpi_dnc_volume.png      how much the merge has to handle: the slab maxima
                        before the merge, the points moved, both relative to
                        the size of the final result, and how evenly the
                        filter work is spread over the ranks.
mpi_dnc_worst_case.png  the antichain, on which every point survives every
                        merge.
"""

import matplotlib.pyplot as plt
import numpy as np

from common import (
    DC_PHASE_COLOR,
    DC_PHASES,
    DC_PROGRAMS,
    MARRY_GO_ROUND_COLOR,
    SEQUENTIAL_STYLE,
    TEXT_SECONDARY,
    format_count,
    load_antichain,
    load_antichain_mpi,
    load_dc_antichain,
    load_dc_timing,
    load_mpi_summary,
    plain_log_axis,
    save,
    sequential_reference,
    style,
)

DIMS = [5, 10]
SIZES = [10000, 100000, 1000000]
LINESTYLE = {5: "-", 10: (0, (4, 2))}
SIZE_MARKER = {10000: "o", 100000: "s", 1000000: "D"}


def process_counts(timing):
    return sorted({int(p) for frame in timing.values() for p in frame.num_processes})


def scaling(timing, marry, sequential):
    figure, axes = plt.subplots(len(DIMS), len(SIZES), figsize=(12, 6.6), sharex=True)

    for row, d in enumerate(DIMS):
        for column, n in enumerate(SIZES):
            axis = axes[row, column]

            for program, (_, label, color) in DC_PROGRAMS.items():
                data = timing[program]
                data = data[(data.dimensions == d) & (data.num_points == n)].sort_values("num_processes")

                if data.empty:
                    continue

                axis.fill_between(data.num_processes, data.min_total, data.max_total, color=color, alpha=0.18, lw=0)
                axis.plot(data.num_processes, data.total, marker="o", color=color, label=label)

            data = marry[(marry.dimensions == d) & (marry.num_points == n)].sort_values("num_processes")

            if not data.empty:
                axis.plot(data.num_processes, data.median_ms, marker="^", color=MARRY_GO_ROUND_COLOR, label="marry-go-round (brute force)")

            if (d, n) in sequential:
                axis.axhline(sequential[(d, n)], label="sequential MAXIMA2", **SEQUENTIAL_STYLE)

            plain_log_axis(axis)
            axis.set_title(f"{d}D, N = {format_count(n)}")

            if row == len(DIMS) - 1:
                axis.set_xlabel("processes P")
                axis.set_xticks(process_counts(timing))

            if column == 0:
                axis.set_ylabel("wall time (ms)")

    handles, labels = axes[1, 1].get_legend_handles_labels()
    figure.legend(handles, labels, loc="upper center", ncol=5, bbox_to_anchor=(0.5, 1.04))
    figure.text(
        0.5,
        -0.01,
        "Median of 3 runs (shaded: fastest to slowest). The marry-go-round was measured up to 10^5 points; "
        "the distributed versions include the sort on rank 0.",
        ha="center",
        color=TEXT_SECONDARY,
        fontsize=8,
    )
    figure.tight_layout()
    save(figure, "mpi_dnc_scaling.png")


def speedup(timing, sequential):
    figure, axes = plt.subplots(1, len(DC_PROGRAMS), figsize=(5.2 * len(DC_PROGRAMS), 4.2), sharey=True)

    highest = max(
        sequential[(d, n)] / rows.total.min()
        for frame in timing.values()
        for (d, n), rows in frame.groupby(["dimensions", "num_points"])
        if (d, n) in sequential
    )

    for axis, (program, (_, label, color)) in zip(axes, DC_PROGRAMS.items()):
        data = timing[program]

        for d in DIMS:
            for n in SIZES:
                rows = data[(data.dimensions == d) & (data.num_points == n)].sort_values("num_processes")

                if rows.empty or (d, n) not in sequential:
                    continue

                ratio = sequential[(d, n)] / rows.total
                shade = {10000: 0.45, 100000: 0.7, 1000000: 1.0}[n]
                axis.plot(
                    rows.num_processes,
                    ratio,
                    ls=LINESTYLE[d],
                    marker=SIZE_MARKER[n],
                    color=color,
                    alpha=shade,
                    label=f"{d}D, N = {format_count(n)}",
                )

        processes = np.array(process_counts(timing))
        axis.plot(processes, processes, color=TEXT_SECONDARY, lw=0.8)
        axis.axhline(1.0, color=TEXT_SECONDARY, lw=0.8)
        axis.annotate("S = P", (3.5, 3.5), xytext=(4, -2), textcoords="offset points", fontsize=7, color=TEXT_SECONDARY)
        axis.annotate("as fast as sequential", (1.6, 1), xytext=(0, -10), textcoords="offset points", fontsize=7, color=TEXT_SECONDARY)
        axis.set_xticks(processes)
        axis.set_xlim(0.6, processes.max() + 0.4)
        axis.set_ylim(0.5, max(4.0, highest * 1.1))
        axis.set_xlabel("processes P")
        axis.set_title(label)

    axes[0].set_ylabel("sequential MAXIMA2 time / parallel time")
    axes[0].legend(ncol=2, loc="lower right", fontsize=7)
    figure.text(0.5, -0.02, "Solid: 5D, dashed: 10D; lighter lines are smaller inputs.", ha="center", color=TEXT_SECONDARY, fontsize=8)
    figure.tight_layout()
    save(figure, "mpi_dnc_speedup.png")


def phases(timing):
    figure, grid = plt.subplots(len(DIMS), len(DC_PROGRAMS), figsize=(3.6 * len(DC_PROGRAMS), 3.6 * len(DIMS)), sharey=True)
    configurations = [(program, d, 1000000) for d in DIMS for program in DC_PROGRAMS]
    axes = grid.ravel()

    for axis, (program, d, n) in zip(axes, configurations):
        data = timing[program]
        data = data[(data.dimensions == d) & (data.num_points == n)].sort_values("num_processes")
        positions = np.arange(len(data))
        parts = data[[key for key, _ in DC_PHASES]].sum(axis=1).values
        bottom = np.zeros(len(data))

        for key, label in DC_PHASES:
            share = data[key].values / parts * 100
            axis.bar(positions, share, 0.8, bottom=bottom, color=DC_PHASE_COLOR[key], label=label, edgecolor="white", linewidth=0.6)
            bottom += share

        axis.set_xticks(positions)
        axis.set_xticklabels(data.num_processes.astype(int))
        axis.set_xlabel("processes P")
        axis.set_ylim(0, 100)
        axis.set_title(f"{DC_PROGRAMS[program][1]}\n{d}D, N = {format_count(n)}", fontsize=9)

    for row in grid:
        row[0].set_ylabel("share of wall time (%)")

    handles, labels = axes[0].get_legend_handles_labels()
    figure.legend(handles, labels, loc="lower center", ncol=len(DC_PHASES), bbox_to_anchor=(0.5, -0.04), fontsize=7.5)
    figure.tight_layout()
    save(figure, "mpi_dnc_phases.png")


def volume(timing):
    figure, (left, right, balance) = plt.subplots(1, 3, figsize=(15, 3.9))

    for program, (_, label, color) in DC_PROGRAMS.items():
        data = timing[program]

        for d in DIMS:
            rows = data[(data.dimensions == d) & (data.num_points == 1000000)].sort_values("num_processes")

            if rows.empty:
                continue

            left.plot(rows.num_processes, rows.local_maxima / rows.maxima, ls=LINESTYLE[d], marker="o", color=color, label=f"{label}, {d}D")
            right.plot(rows.num_processes, rows.exchanged_points / rows.maxima, ls=LINESTYLE[d], marker="o", color=color, label=f"{label}, {d}D")

            if program != "tree" and d == 10:
                balance.plot(rows.num_processes, rows.filter_imbalance, ls=LINESTYLE[d], marker="o", color=color, label=f"{label}, {d}D")

    left.set_title("Slab maxima before the merge, N = 1M")
    left.set_ylabel("slab maxima / final maxima")
    right.set_title("Points moved during the merge, N = 1M")
    right.set_ylabel("points received, all ranks / final maxima")

    balance.set_title("Filter work across ranks, 10D, N = 1M")
    balance.set_ylabel("slowest rank / mean rank (filter time)")
    balance.axhline(1.0, color=TEXT_SECONDARY, lw=0.8)
    balance.legend(loc="upper left", fontsize=7)

    for axis in (left, right, balance):
        axis.set_xlabel("processes P")
        axis.set_xticks(process_counts(timing))

    right.legend(loc="upper left", fontsize=7)
    figure.text(0.5, -0.02, "Solid: 5D, dashed: 10D. The all-gather and rotation versions use the same 2P slabs, so their lines coincide on the left; the tree uses P. "
        "The tree is left out of the balance panel: its ranks drop out of the merge level by level by design.", ha="center", color=TEXT_SECONDARY, fontsize=8)
    figure.tight_layout()
    save(figure, "mpi_dnc_volume.png")


def worst_case():
    antichain = load_antichain()
    sequential = antichain[antichain.algorithm == "maxima2"].set_index(["dimensions", "num_points"]).median_ms.to_dict()
    marry = load_antichain_mpi()
    programs = {program: load_dc_antichain(program) for program in DC_PROGRAMS}
    configurations = [(d, n) for d in DIMS for n in (10000, 100000)]

    figure, axes = plt.subplots(1, len(configurations), figsize=(3.2 * len(configurations), 3.9))

    for axis, (d, n) in zip(axes, configurations):
        for program, (_, label, color) in DC_PROGRAMS.items():
            data = programs[program]
            data = data[(data.dimensions == d) & (data.num_points == n)].sort_values("num_processes")
            axis.plot(data.num_processes, data.total, marker="o", color=color, label=label)

        data = marry[(marry.dimensions == d) & (marry.num_points == n)].sort_values("num_processes")
        axis.plot(data.num_processes, data.total, marker="^", color=MARRY_GO_ROUND_COLOR, label="marry-go-round (brute force)")
        axis.axhline(sequential[(d, n)], label="sequential MAXIMA2", **SEQUENTIAL_STYLE)

        plain_log_axis(axis)
        axis.set_title(f"{d}D, N = {format_count(n)}")
        axis.set_xlabel("processes P")
        axis.set_xticks(sorted({int(p) for frame in programs.values() for p in frame.num_processes}))

    axes[0].set_ylabel("wall time (ms)")
    handles, labels = axes[0].get_legend_handles_labels()
    figure.legend(handles, labels, loc="upper center", ncol=5, bbox_to_anchor=(0.5, 1.02))
    figure.suptitle("Antichain: every point is maximal and survives every merge", y=1.08, fontsize=10)
    figure.tight_layout()
    save(figure, "mpi_dnc_worst_case.png")


def main():
    style()
    timing = {program: load_dc_timing(program) for program in DC_PROGRAMS}
    sequential = sequential_reference()
    marry = load_mpi_summary()

    scaling(timing, marry, sequential)
    speedup(timing, sequential)
    phases(timing)
    volume(timing)
    worst_case()

    for program in DC_PROGRAMS:
        data = timing[program]

        for (d, n), rows in data.groupby(["dimensions", "num_points"]):
            best = rows.loc[rows.total.idxmin()]
            print(
                f"{program} {d}D N={n}: P=1 {rows[rows.num_processes == 1].total.iloc[0]:.1f} ms, "
                f"best P={int(best.num_processes)} {best.total:.1f} ms, sequential {sequential.get((d, n), float('nan')):.1f} ms"
            )


if __name__ == "__main__":
    main()

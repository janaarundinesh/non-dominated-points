"""The MPI marry-go-round, measured on the same machine as the sequential code.

mpi_scaling.png     speed-up over its own one-process run, and wall time
                    relative to sequential MAXIMA2, against P, for every
                    dimension at N = 10^4 and 10^5.
mpi_phases.png      where the wall time goes as P grows, on uniform data.
mpi_worst_case.png  the same breakdown on the antichain.

Phase times are those of the rank that finished last. The uniform breakdown
shows the repetition with the median wall time, whose phases add up to its
total; the antichain file stores the median of each phase, so there the shares
are taken of the sum of the phases.
"""

import matplotlib.pyplot as plt
import numpy as np

from common import (
    DIMENSION_COLOR,
    DIMENSION_MARKER,
    DIMENSIONS,
    PHASE_COLOR,
    PHASES,
    TEXT_SECONDARY,
    format_count,
    label_end,
    load_antichain,
    load_antichain_mpi,
    load_mpi_summary,
    load_mpi_timing,
    load_serial,
    plain_log_axis,
    save,
    style,
)

SIZES = [10000, 100000]


def scaling(summary, serial):
    m2 = serial[serial.algorithm == "maxima2"].set_index(["dimensions", "num_points"]).median_ms

    figure, axes = plt.subplots(2, 2, figsize=(10, 7.2), sharex=True)

    for column, n in enumerate(SIZES):
        top, bottom = axes[0, column], axes[1, column]
        processes = np.arange(1, summary.num_processes.max() + 1)
        top.plot(processes, processes, color=TEXT_SECONDARY, lw=0.8)
        label_end(top, processes[-1], processes[-1], "S = P", TEXT_SECONDARY)

        for d in DIMENSIONS:
            data = summary[(summary.dimensions == d) & (summary.num_points == n)].sort_values("num_processes")

            if data.empty:
                continue

            t1 = data[data.num_processes == 1].median_ms.iloc[0]
            color, marker = DIMENSION_COLOR[d], DIMENSION_MARKER[d]
            top.plot(data.num_processes, t1 / data.median_ms, marker=marker, color=color, label=f"d = {d}")
            relative = data.median_ms / m2[(d, n)]
            bottom.plot(data.num_processes, relative, marker=marker, color=color, label=f"d = {d}")

        top.set_yscale("log")
        top.set_title(f"Speed-up over one process, N = {format_count(n)}")
        top.set_ylabel("T(1) / T(P)")

        bottom.axhline(1.0, color=TEXT_SECONDARY, lw=0.8)
        bottom.annotate("as fast as sequential MAXIMA2", (1, 1.0), xytext=(2, 3), textcoords="offset points", fontsize=7, color=TEXT_SECONDARY)
        bottom.set_yscale("log")
        bottom.set_title(f"MPI time / sequential MAXIMA2 time, N = {format_count(n)}")
        bottom.set_ylabel("ratio (below 1: MPI is faster)")
        bottom.set_xlabel("processes P")
        bottom.set_xticks(processes)

    axes[0, 0].legend(ncol=2, loc="upper left")
    figure.text(
        0.5,
        -0.01,
        f"Median of {int(summary.repetitions.min())} runs per point; one 10-core machine (4 performance, 6 efficiency cores). "
        "Speed-up above P comes from the quadratic local work shrinking as (N/P)^2.",
        ha="center",
        color=TEXT_SECONDARY,
        fontsize=8,
    )
    figure.tight_layout()
    save(figure, "mpi_scaling.png")


def phases(frame, configurations, reference, name, title):
    figure, axes = plt.subplots(2, len(configurations), figsize=(3.4 * len(configurations), 6.2), sharex="col", gridspec_kw={"height_ratios": [1, 1.2]})

    for column, (d, n) in enumerate(configurations):
        top, bottom = axes[0, column], axes[1, column]
        data = frame[(frame.dimensions == d) & (frame.num_points == n)].sort_values("num_processes")
        positions = np.arange(len(data))

        top.plot(positions, data.total, marker="o", color=TEXT_SECONDARY, label="MPI wall time")
        sequential = reference.get((d, n))

        if sequential is not None:
            top.axhline(sequential, color="#257de0", lw=1.2, ls=(0, (4, 3)), label="sequential MAXIMA2")

        plain_log_axis(top)
        top.set_title(f"{d}D, N = {format_count(n)}")

        bottom_edge = np.zeros(len(data))
        parts = data[[key for key, _ in PHASES]].sum(axis=1).values

        for key, label in PHASES:
            share = data[key].values / parts * 100
            bottom.bar(positions, share, 0.8, bottom=bottom_edge, color=PHASE_COLOR[key], label=label, edgecolor="white", linewidth=0.6)
            bottom_edge += share

        bottom.set_ylim(0, 100)
        bottom.set_xticks(positions)
        bottom.set_xticklabels(data.num_processes.astype(int))
        bottom.set_xlabel("processes P")

    axes[0, 0].set_ylabel("time (ms)")
    axes[1, 0].set_ylabel("share of wall time (%)")
    axes[0, 0].legend(loc="upper right", fontsize=7)
    handles, labels = axes[1, 0].get_legend_handles_labels()
    figure.legend(handles, labels, loc="lower center", ncol=len(PHASES), bbox_to_anchor=(0.5, -0.04), fontsize=7.5)
    figure.suptitle(title, y=1.01)
    figure.tight_layout()
    save(figure, name)


def main():
    style()
    serial = load_serial()
    scaling(load_mpi_summary(), serial)

    m2 = serial[serial.algorithm == "maxima2"].set_index(["dimensions", "num_points"]).median_ms.to_dict()
    timing = load_mpi_timing()
    configurations = sorted({(int(d), int(n)) for d, n in zip(timing.dimensions, timing.num_points)})
    phases(timing, configurations, m2, "mpi_phases.png", "Uniform data: where the MPI wall time goes")

    antichain = load_antichain()
    m2_antichain = antichain[antichain.algorithm == "maxima2"].set_index(["dimensions", "num_points"]).median_ms.to_dict()
    worst = load_antichain_mpi()
    swept = worst.groupby(["dimensions", "num_points"]).num_processes.nunique()
    configurations = sorted((int(d), int(n)) for (d, n), count in swept.items() if count > 1)
    phases(worst, configurations, m2_antichain, "mpi_worst_case.png", "Antichain: where the MPI wall time goes")


if __name__ == "__main__":
    main()

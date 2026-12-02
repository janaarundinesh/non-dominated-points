"""One node against several nodes, from a campaign of jobs/mpi_multi_node.sbatch.

    python3 plots/fig_cluster.py results/cluster/multi_node_<job id>

cluster_placement_scaling.png  wall time against P, packed (ranks fill one node
                               before the next) and spread (ranks dealt over
                               all nodes), with the sequential MAXIMA2 measured
                               on the same cluster.
cluster_placement_penalty.png  spread time over packed time at the same P: how
                               much the network costs each program.
cluster_placement_phases.png   where the wall time goes in both placements, for
                               the largest input.
"""

import sys
from pathlib import Path

import matplotlib.pyplot as plt
import numpy as np
import pandas as pd

from common import (
    DC_PHASE_COLOR,
    DC_PHASES,
    DC_PROGRAMS,
    MARRY_GO_ROUND_COLOR,
    PHASES,
    SEQUENTIAL_STYLE,
    TEXT_SECONDARY,
    format_count,
    load_dc_timing,
    load_timing_file,
    plain_log_axis,
    require,
    save,
    style,
)

PLACEMENTS = {
    "packed": ("packed: fewest nodes", "-", "o", "full"),
    "spread": ("spread: all nodes", (0, (4, 2)), "o", "none"),
}
LINESTYLE = {5: "-", 10: (0, (4, 2))}
SIZE_MARKER = {10000: "o", 100000: "s", 1000000: "D"}


def load_campaign(campaign):
    programs = {}

    for placement in PLACEMENTS:
        directory = campaign / placement / "results"

        for program in DC_PROGRAMS:
            if (directory / f"{DC_PROGRAMS[program][0]}_timing.csv").exists():
                programs[(program, placement)] = load_dc_timing(program, directory)

        marry = directory / "mpi_marry_go_round_timing.csv"

        if marry.exists():
            programs[("marry", placement)] = load_timing_file(marry, [key for key, _ in PHASES])

    # A one-process run is the same in both placements and is measured once.
    for program in {program for program, _ in programs}:
        if (program, "packed") in programs and (program, "spread") in programs:
            single = programs[(program, "packed")]
            single = single[single.num_processes == 1]
            programs[(program, "spread")] = pd.concat([single, programs[(program, "spread")]]).reset_index(drop=True)

    require(campaign / "sequential.csv", campaign / "placement.csv")
    sequential = pd.read_csv(campaign / "sequential.csv").groupby(["dimensions", "num_points"]).median_ms.median().to_dict()
    placement = pd.read_csv(campaign / "placement.csv")

    return programs, sequential, placement


def program_style(program):
    if program == "marry":
        return "marry-go-round (brute force)", MARRY_GO_ROUND_COLOR

    return DC_PROGRAMS[program][1], DC_PROGRAMS[program][2]


def one_node_limit(placement):
    """Largest P that the packed placement keeps on one node."""
    packed = placement[(placement.placement == "packed") & (placement.nodes_used == 1)]

    return int(packed.num_processes.max()) if not packed.empty else None


def process_axis(axis, counts):
    axis.set_xscale("log", base=2)
    axis.set_xticks(counts)
    axis.set_xticklabels([str(count) for count in counts])
    axis.minorticks_off()


def mark_node_limit(axis, limit):
    if limit is not None:
        axis.axvline(limit, color=TEXT_SECONDARY, lw=0.8, ls=":")


def scaling(programs, sequential, limit):
    frames = list(programs.values())
    configurations = sorted({(int(d), int(n)) for frame in frames for d, n in zip(frame.dimensions, frame.num_points)})
    dims = sorted({d for d, _ in configurations})
    sizes = sorted({n for _, n in configurations})
    counts = sorted({int(p) for frame in frames for p in frame.num_processes})

    figure, axes = plt.subplots(len(dims), len(sizes), figsize=(4 * len(sizes), 3.3 * len(dims)), squeeze=False, sharex=True)

    for row, d in enumerate(dims):
        for column, n in enumerate(sizes):
            axis = axes[row, column]

            for (program, placement), frame in sorted(programs.items()):
                data = frame[(frame.dimensions == d) & (frame.num_points == n)].sort_values("num_processes")

                if data.empty:
                    continue

                label, color = program_style(program)
                placement_label, linestyle, marker, fill = PLACEMENTS[placement]
                axis.plot(
                    data.num_processes,
                    data.total,
                    ls=linestyle,
                    marker=marker,
                    fillstyle=fill,
                    color=color,
                    label=f"{label}, {placement_label}",
                )

            if (d, n) in sequential:
                axis.axhline(sequential[(d, n)], label="sequential MAXIMA2, same cluster", **SEQUENTIAL_STYLE)

            mark_node_limit(axis, limit)
            plain_log_axis(axis)
            process_axis(axis, counts)
            axis.set_title(f"{d}D, N = {format_count(n)}")

            if row == len(dims) - 1:
                axis.set_xlabel("processes P")

            if column == 0:
                axis.set_ylabel("wall time (ms)")

    handles, labels = [], []

    for axis in axes.flat:
        for handle, label in zip(*axis.get_legend_handles_labels()):
            if label not in labels:
                handles.append(handle)
                labels.append(label)

    figure.legend(handles, labels, loc="upper center", ncol=3, bbox_to_anchor=(0.5, 1.06))
    note = "Median of the repetitions. Dotted line: the last P that fits on one node, where the packed run is a single-node run."
    figure.text(0.5, -0.01, note, ha="center", color=TEXT_SECONDARY, fontsize=8)
    figure.tight_layout()
    save(figure, "cluster_placement_scaling.png")


def penalty(programs, limit):
    names = [program for program in ["tree", "slab", "marry"] if (program, "packed") in programs and (program, "spread") in programs]

    if not names:
        return

    figure, axes = plt.subplots(1, len(names), figsize=(4.2 * len(names), 3.8), squeeze=False, sharey=True)
    counts = set()

    for axis, program in zip(axes[0], names):
        packed = programs[(program, "packed")]
        spread = programs[(program, "spread")]
        both = packed.merge(spread, on=["dimensions", "num_points", "num_processes"], suffixes=("_packed", "_spread"))
        both = both[both.num_processes > 1]
        label, color = program_style(program)

        for (d, n), rows in both.groupby(["dimensions", "num_points"]):
            rows = rows.sort_values("num_processes")
            counts.update(int(p) for p in rows.num_processes)
            shade = {10000: 0.45, 100000: 0.7, 1000000: 1.0}.get(int(n), 1.0)
            axis.plot(
                rows.num_processes,
                rows.total_spread / rows.total_packed,
                ls=LINESTYLE.get(int(d), "-"),
                marker=SIZE_MARKER.get(int(n), "o"),
                color=color,
                alpha=shade,
                label=f"{int(d)}D, N = {format_count(n)}",
            )

        axis.axhline(1.0, color=TEXT_SECONDARY, lw=0.8)
        mark_node_limit(axis, limit)
        axis.set_title(label)
        axis.set_xlabel("processes P")

    for axis in axes[0]:
        process_axis(axis, sorted(counts))

    axes[0, 0].set_ylabel("spread time / packed time")
    axes[0, 0].legend(fontsize=7)
    figure.text(
        0.5,
        -0.03,
        "Above 1: spreading the same number of processes over more nodes makes the run slower. "
        "Solid: 5D, dashed: 10D; lighter lines are smaller inputs.",
        ha="center",
        color=TEXT_SECONDARY,
        fontsize=8,
    )
    figure.tight_layout()
    save(figure, "cluster_placement_penalty.png")


def phases(programs):
    panels = [(program, placement) for program in DC_PROGRAMS for placement in PLACEMENTS if (program, placement) in programs]

    if not panels:
        return

    largest = max(int(programs[panel].num_points.max()) for panel in panels)
    dimension = max(int(programs[panel].dimensions.max()) for panel in panels)
    keys = [key for key, _ in DC_PHASES]

    figure, axes = plt.subplots(1, len(panels), figsize=(3.4 * len(panels), 4.0), sharey=True, squeeze=False)

    for axis, (program, placement) in zip(axes[0], panels):
        data = programs[(program, placement)]
        data = data[(data.dimensions == dimension) & (data.num_points == largest)].sort_values("num_processes")
        positions = np.arange(len(data))
        parts = data[keys].sum(axis=1).values
        bottom = np.zeros(len(data))

        for key, label in DC_PHASES:
            share = data[key].values / parts * 100
            axis.bar(positions, share, 0.8, bottom=bottom, color=DC_PHASE_COLOR[key], label=label, edgecolor="white", linewidth=0.6)
            bottom += share

        axis.set_xticks(positions)
        axis.set_xticklabels(data.num_processes.astype(int))
        axis.set_xlabel("processes P")
        axis.set_ylim(0, 100)
        axis.set_title(f"{DC_PROGRAMS[program][1].split(' (')[0]}\n{PLACEMENTS[placement][0]}", fontsize=9)

    axes[0, 0].set_ylabel(f"share of wall time (%), {dimension}D, N = {format_count(largest)}")
    handles, labels = axes[0, 0].get_legend_handles_labels()
    figure.legend(handles, labels, loc="lower center", ncol=len(DC_PHASES), bbox_to_anchor=(0.5, -0.08), fontsize=7.5)
    figure.tight_layout()
    save(figure, "cluster_placement_phases.png")


def main():
    if len(sys.argv) != 2:
        raise SystemExit("usage: python3 plots/fig_cluster.py results/cluster/<campaign directory>")

    campaign = Path(sys.argv[1]).resolve()
    style()
    programs, sequential, placement = load_campaign(campaign)

    if not programs:
        raise SystemExit(f"No timing CSVs under {campaign}/packed/results or {campaign}/spread/results.")

    limit = one_node_limit(placement)

    scaling(programs, sequential, limit)
    penalty(programs, limit)
    phases(programs)

    print(placement.to_string(index=False))

    for (program, placement_name), frame in sorted(programs.items()):
        for (d, n), rows in frame.groupby(["dimensions", "num_points"]):
            best = rows.loc[rows.total.idxmin()]
            print(
                f"{program} {placement_name} {d}D N={n}: best P={int(best.num_processes)} {best.total:.1f} ms, "
                f"sequential {sequential.get((d, n), float('nan')):.1f} ms"
            )


if __name__ == "__main__":
    main()

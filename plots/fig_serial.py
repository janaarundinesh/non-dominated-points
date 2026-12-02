"""Sequential results on uniform random data.

serial_runtime.png  runtime against N for every dimension, MAXIMA2 against the
                    quadratic baseline, with the spread of the repetitions and
                    the million-point runs of MAXIMA2.
serial_speedup.png  how much faster MAXIMA2 is than brute force, against N and
                    against the share of points that are maximal.
"""

import matplotlib.pyplot as plt
import pandas as pd

from common import (
    ALGORITHM_COLOR,
    ALGORITHM_LABEL,
    DIMENSION_COLOR,
    DIMENSION_MARKER,
    DIMENSIONS,
    TEXT_SECONDARY,
    load_large,
    load_serial,
    save,
    style,
)

COLUMNS = ["num_points", "median_ms", "min_ms", "max_ms"]


def runtime(serial, large):
    figure, axes = plt.subplots(2, 3, figsize=(10, 6), sharex=True, sharey=True)

    for axis, d in zip(axes.flat, DIMENSIONS):
        for algorithm in ("brute_force", "maxima2"):
            data = serial[(serial.dimensions == d) & (serial.algorithm == algorithm)]
            data = data.sort_values("num_points")

            if algorithm == "maxima2":
                extra = large[(large.dimensions == d) & (large.num_points > data.num_points.max())]
                data = pd.concat([data[COLUMNS], extra[COLUMNS]]).sort_values("num_points")

            color = ALGORITHM_COLOR[algorithm]
            axis.fill_between(data.num_points, data.min_ms, data.max_ms, color=color, alpha=0.18, lw=0)
            axis.plot(data.num_points, data.median_ms, marker="o", color=color, label=ALGORITHM_LABEL[algorithm])

        axis.set_title(f"d = {d}")
        axis.set_xscale("log")
        axis.set_yscale("log")

    for axis in axes[1]:
        axis.set_xlabel("number of points N")

    for axis in axes[:, 0]:
        axis.set_ylabel("time (ms)")

    handles, labels = axes[0, 0].get_legend_handles_labels()
    figure.legend(handles, labels, loc="upper center", ncol=2, bbox_to_anchor=(0.5, 1.03))
    figure.text(
        0.5,
        -0.02,
        "Median of 10 repetitions (shaded: minimum to maximum). N = 10^6 is MAXIMA2 only, median of 5.",
        ha="center",
        color=TEXT_SECONDARY,
        fontsize=8,
    )
    figure.tight_layout()
    save(figure, "serial_runtime.png")


def speedup(serial):
    m2 = serial[serial.algorithm == "maxima2"].set_index(["dimensions", "num_points"])
    bf = serial[serial.algorithm == "brute_force"].set_index(["dimensions", "num_points"])
    ratio = (bf.median_ms / m2.median_ms).rename("ratio").reset_index()
    fraction = (m2.maxima / m2.index.get_level_values("num_points")).rename("fraction").reset_index()

    figure, (left, right) = plt.subplots(1, 2, figsize=(10, 3.8))

    for d in DIMENSIONS:
        data = ratio[ratio.dimensions == d].sort_values("num_points")
        left.plot(data.num_points, data.ratio, marker=DIMENSION_MARKER[d], color=DIMENSION_COLOR[d], label=f"d = {d}")

    left.axhline(1.0, color=TEXT_SECONDARY, lw=0.8)
    left.set_xscale("log")
    left.set_yscale("log")
    left.set_xlabel("number of points N")
    left.set_ylabel("brute force time / MAXIMA2 time")
    left.set_title("Advantage of MAXIMA2 grows with N")
    left.legend(ncol=2, loc="upper left")

    for n, marker in ((10000, "o"), (100000, "s")):
        x = fraction[fraction.num_points == n].set_index("dimensions").fraction
        y = ratio[ratio.num_points == n].set_index("dimensions").ratio

        for d in DIMENSIONS:
            right.scatter(x[d] * 100, y[d], color=DIMENSION_COLOR[d], marker=marker, s=30, zorder=3)
            right.annotate(f"{d}D", (x[d] * 100, y[d]), xytext=(4, -3), textcoords="offset points", fontsize=7)

        right.plot(x.sort_index() * 100, y.sort_index(), color=TEXT_SECONDARY, lw=0.8, zorder=2)
        right.annotate(f"N = {n:,}", (x[10] * 100, y[10]), xytext=(4, 8), textcoords="offset points", fontsize=8, color=TEXT_SECONDARY)

    right.set_xscale("log")
    right.set_xlabel("maxima as % of the input")
    right.set_ylabel("brute force time / MAXIMA2 time")
    right.set_title("Fewer maxima, earlier exits for brute force")

    figure.tight_layout()
    save(figure, "serial_speedup.png")


def main():
    style()
    serial = load_serial()
    large = load_large()
    runtime(serial, large)
    speedup(serial)


if __name__ == "__main__":
    main()

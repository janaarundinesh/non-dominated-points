"""How large the output is, and how much it depends on the particular dataset.

output_size.png       measured number of maxima against N for every dimension,
                      next to the exact expectation for i.i.d. coordinates.
dataset_variance.png  MAXIMA2 on freshly generated datasets of the same size:
                      spread of the runtime between datasets against the spread
                      between repetitions on one dataset, and the maxima count
                      against its expectation.
"""

import matplotlib.pyplot as plt
import numpy as np
import pandas as pd

from common import (
    DIMENSION_COLOR,
    DIMENSION_MARKER,
    DIMENSIONS,
    TEXT_SECONDARY,
    VARIANCE_CSV,
    expected_maxima,
    format_count,
    label_end,
    load_large,
    load_serial,
    require,
    save,
    style,
)


def output_size(serial, large):
    m2 = serial[serial.algorithm == "maxima2"][["dimensions", "num_points", "maxima"]]
    counts = pd.concat([m2, large[["dimensions", "num_points", "maxima"]]]).drop_duplicates(["dimensions", "num_points"])

    figure, (left, right) = plt.subplots(1, 2, figsize=(10, 3.9))
    grid = np.unique(np.logspace(np.log10(50), 6, 60).astype(int))

    for d in DIMENSIONS:
        data = counts[counts.dimensions == d].sort_values("num_points")
        expected = expected_maxima(d, grid)
        left.plot(grid, expected, color=DIMENSION_COLOR[d], lw=1.0, alpha=0.7)
        left.plot(data.num_points, data.maxima, ls="none", marker=DIMENSION_MARKER[d], color=DIMENSION_COLOR[d], label=f"d = {d}")
        label_end(left, grid[-1], expected[-1], f"{d}D")

        ratio = data.maxima.values / expected_maxima(d, data.num_points.values)
        right.plot(data.num_points, ratio, marker=DIMENSION_MARKER[d], color=DIMENSION_COLOR[d], label=f"d = {d}")

    left.set_xscale("log")
    left.set_yscale("log")
    left.set_xlabel("number of points N")
    left.set_ylabel("number of maxima")
    left.set_title("Output size (markers: measured, lines: expectation)")
    left.legend(ncol=2, loc="upper left")

    right.axhline(1.0, color=TEXT_SECONDARY, lw=0.8)
    right.set_xscale("log")
    right.set_xlabel("number of points N")
    right.set_ylabel("measured / expected maxima")
    right.set_title("One dataset per size: deviation from the expectation")
    right.set_ylim(0.5, 1.5)

    figure.tight_layout()
    save(figure, "output_size.png")


def variance():
    require(VARIANCE_CSV)
    frame = pd.read_csv(VARIANCE_CSV)
    configurations = frame.groupby(["dimensions", "num_points"]).size().index.tolist()

    figure, (left, right) = plt.subplots(1, 2, figsize=(10, 3.8))
    labels = []

    for position, (d, n) in enumerate(configurations):
        data = frame[(frame.dimensions == d) & (frame.num_points == n)].reset_index(drop=True)
        mean_time = data.median_ms.mean()
        offsets = np.linspace(-0.25, 0.25, len(data))
        color = DIMENSION_COLOR[d]

        left.errorbar(
            position + offsets,
            data.median_ms / mean_time,
            yerr=[(data.median_ms - data.min_ms) / mean_time, (data.max_ms - data.median_ms) / mean_time],
            fmt="o",
            color=color,
            ms=3.5,
            elinewidth=0.8,
            capsize=0,
        )

        expected = expected_maxima(d, [n])[0]
        right.scatter(position + offsets, data.maxima / expected, color=color, s=14, zorder=3)
        sd = data.maxima.std(ddof=1) / data.maxima.mean() * 100
        right.annotate(f"sd {sd:.0f}%", (position, 1.32), ha="center", fontsize=7, color=TEXT_SECONDARY)
        labels.append(f"{d}D, N = {format_count(n)}")

    for axis in (left, right):
        axis.axhline(1.0, color=TEXT_SECONDARY, lw=0.8)
        axis.set_xticks(range(len(configurations)))
        axis.set_xticklabels(labels)

    left.set_ylabel("time / mean over datasets")
    left.set_title("Runtime: one marker per dataset, bar = its repetitions")
    right.set_ylabel("maxima / expected maxima")
    right.set_title("Output size per dataset")
    right.set_ylim(0.6, 1.4)

    figure.tight_layout()
    save(figure, "dataset_variance.png")

    summary = frame.groupby(["dimensions", "num_points"]).agg(
        datasets=("maxima", "size"),
        time_mean=("median_ms", "mean"),
        time_sd=("median_ms", "std"),
        maxima_mean=("maxima", "mean"),
        maxima_sd=("maxima", "std"),
    )
    print(summary.round(2).to_string())


def main():
    style()
    output_size(load_serial(), load_large())
    variance()


if __name__ == "__main__":
    main()

"""Uniform data against the antichain, the input on which nothing is pruned.

worst_case.png  three panels:
  * slowdown of MAXIMA2 on the antichain relative to uniform data of the same
    size, against N;
  * the same for brute force, which loses its early exit;
  * both algorithms on both inputs at N = 10 000, against d.
"""

import matplotlib.pyplot as plt
import numpy as np

from common import (
    ALGORITHM_COLOR,
    DIMENSION_COLOR,
    DIMENSION_MARKER,
    DIMENSIONS,
    TEXT_SECONDARY,
    label_end,
    load_antichain,
    load_serial,
    save,
    style,
)

COMPARISON_SIZE = 10000


def slowdown(axis, uniform, antichain, algorithm, title, end_labels):
    u = uniform[uniform.algorithm == algorithm].set_index(["dimensions", "num_points"]).median_ms
    a = antichain[antichain.algorithm == algorithm].set_index(["dimensions", "num_points"]).median_ms
    ratio = (a / u).dropna().rename("ratio").reset_index()

    for d in DIMENSIONS:
        data = ratio[ratio.dimensions == d].sort_values("num_points")
        axis.plot(data.num_points, data.ratio, marker=DIMENSION_MARKER[d], color=DIMENSION_COLOR[d], label=f"d = {d}")
        if end_labels:
            label_end(axis, data.num_points.iloc[-1], data.ratio.iloc[-1], f"{d}D")

    axis.axhline(1.0, color=TEXT_SECONDARY, lw=0.8)
    axis.set_xscale("log")
    axis.set_yscale("log")
    axis.set_xlabel("number of points N")
    axis.set_title(title)


def main():
    style()
    uniform = load_serial()
    antichain = load_antichain()

    figure, axes = plt.subplots(1, 3, figsize=(12, 3.9))

    slowdown(axes[0], uniform, antichain, "maxima2", "MAXIMA2: antichain / uniform", False)
    slowdown(axes[1], uniform, antichain, "brute_force", "Brute force: antichain / uniform", True)
    axes[0].set_ylabel("time on antichain / time on uniform data")
    axes[0].legend(ncol=2, loc="upper left")

    right = axes[2]
    width = 0.2
    x = np.arange(len(DIMENSIONS))
    bars = [
        ("maxima2", uniform, "MAXIMA2, uniform", None),
        ("maxima2", antichain, "MAXIMA2, antichain", "////"),
        ("brute_force", uniform, "brute force, uniform", None),
        ("brute_force", antichain, "brute force, antichain", "////"),
    ]

    for offset, (algorithm, frame, label, hatch) in zip((-1.5, -0.5, 0.5, 1.5), bars):
        data = frame[(frame.algorithm == algorithm) & (frame.num_points == COMPARISON_SIZE)].set_index("dimensions").median_ms
        values = [data[d] for d in DIMENSIONS]
        color = ALGORITHM_COLOR[algorithm]
        right.bar(
            x + offset * width,
            values,
            width * 0.9,
            color=color if hatch is None else "white",
            edgecolor=color,
            hatch=hatch,
            linewidth=0.8,
            label=label,
        )

    right.set_yscale("log")
    right.set_xticks(x)
    right.set_xticklabels([str(d) for d in DIMENSIONS])
    right.set_xlabel("dimension d")
    right.set_ylabel("time (ms)")
    right.set_title(f"Both inputs at N = {COMPARISON_SIZE:,}")
    right.legend(loc="upper left", ncol=2, fontsize=7)
    right.set_ylim(top=right.get_ylim()[1] * 6)

    figure.tight_layout()
    save(figure, "worst_case.png")


if __name__ == "__main__":
    main()

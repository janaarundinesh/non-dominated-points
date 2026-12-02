"""Memory of MAXIMA2 on the large-input runs.

memory.png  peak resident memory against N, and the memory one run adds per
            point next to the model of what the code allocates:
              working copy   one Item (24 B vector header) plus its d doubles,
                             rounded up to the 16-byte allocation quantum;
              workspace      one empty Item and two double keys per point.
"""

import matplotlib.pyplot as plt
import numpy as np

from common import (
    DIMENSION_COLOR,
    DIMENSION_MARKER,
    DIMENSIONS,
    TEXT_SECONDARY,
    load_large,
    save,
    style,
)

VECTOR_HEADER = 24
ALLOCATION_QUANTUM = 16
MEGABYTE = 1024 * 1024


def model_bytes_per_point(d):
    coordinates = int(np.ceil(8 * d / ALLOCATION_QUANTUM)) * ALLOCATION_QUANTUM
    working_copy = VECTOR_HEADER + coordinates
    workspace = VECTOR_HEADER + 2 * 8

    return working_copy + workspace


def main():
    style()
    large = load_large()

    figure, (left, right) = plt.subplots(1, 2, figsize=(10, 3.9))

    for d in DIMENSIONS:
        data = large[large.dimensions == d].sort_values("num_points")
        left.plot(data.num_points, data.peak_rss_mb, marker=DIMENSION_MARKER[d], color=DIMENSION_COLOR[d], label=f"d = {d}")

    left.set_xscale("log")
    left.set_yscale("log")
    left.set_xlabel("number of points N")
    left.set_ylabel("peak resident memory (MB)")
    left.set_title("Process high-water mark, input included")
    left.legend(ncol=2, loc="upper left")

    model = [model_bytes_per_point(d) for d in DIMENSIONS]
    right.step(DIMENSIONS, model, where="mid", color=TEXT_SECONDARY, lw=1.2, label="allocation model")

    for n, marker, color in ((100000, "o", "#257de0"), (1000000, "s", "#f47230")):
        data = large[large.num_points == n].set_index("dimensions").reindex(DIMENSIONS)
        per_point = data.extra_rss_mb * MEGABYTE / n
        right.plot(DIMENSIONS, per_point, ls="none", marker=marker, ms=6, color=color, label=f"measured, N = {n:,}")
        print(f"N={n}: " + ", ".join(f"d={d}: {v:.1f} (model {m})" for d, v, m in zip(DIMENSIONS, per_point, model)))

    right.set_xticks(DIMENSIONS)
    right.set_xlabel("dimension d")
    right.set_ylabel("memory added by one run (bytes per point)")
    right.set_title("Extra memory is linear in N and matches the model")
    right.set_ylim(100, 155)
    right.legend(loc="upper left")

    figure.tight_layout()
    save(figure, "memory.png")


if __name__ == "__main__":
    main()

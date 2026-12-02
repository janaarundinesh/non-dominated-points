"""Measured growth of MAXIMA2 against the O(N log^(d-2) N) bound.

complexity.png  three panels:
  * time / (N log2^(d-2) N) on uniform data, scaled to 1 at N = 1000; a curve
    that stays at or below 1 grows no faster than the bound;
  * the same for the antichain, the input on which every point is maximal;
  * the exponent p of t ~ N^p fitted over N = 10^3 .. 10^5, for both inputs,
    next to the exponent the bound itself has over the same range.
"""

import matplotlib.pyplot as plt
import numpy as np

from common import (
    DIMENSION_COLOR,
    DIMENSION_MARKER,
    DIMENSIONS,
    TEXT_SECONDARY,
    bound,
    fitted_exponent,
    load_antichain,
    load_large,
    load_serial,
    save,
    style,
)

FIT_SIZES = [1000, 10000, 100000]
REFERENCE_SIZE = 1000


def normalised(axis, frame, title):
    for d in DIMENSIONS:
        data = frame[frame.dimensions == d].sort_values("num_points")
        data = data[data.num_points >= REFERENCE_SIZE]
        cost = data.median_ms.values / bound(data.num_points.values, d)
        reference = cost[0]
        axis.plot(data.num_points, cost / reference, marker=DIMENSION_MARKER[d], color=DIMENSION_COLOR[d], label=f"d = {d}")

    axis.axhline(1.0, color=TEXT_SECONDARY, lw=0.8)
    axis.set_xscale("log")
    axis.set_yscale("log")
    axis.set_xlabel("number of points N")
    axis.set_title(title)


def main():
    style()

    serial = load_serial()
    uniform = serial[serial.algorithm == "maxima2"]
    large = load_large()
    uniform = uniform.merge(large[["dimensions", "num_points", "median_ms"]], how="outer", on=["dimensions", "num_points"], suffixes=("", "_large"))
    uniform["median_ms"] = uniform.median_ms.fillna(uniform.median_ms_large)

    antichain = load_antichain()
    antichain = antichain[antichain.algorithm == "maxima2"]

    figure, axes = plt.subplots(1, 3, figsize=(12, 3.9))

    normalised(axes[0], uniform, "Uniform data")
    normalised(axes[1], antichain, "Antichain (every point maximal)")
    axes[0].set_ylabel(r"$t \,/\, (N \log_2^{d-2} N)$, relative to $N = 1000$")
    axes[0].legend(ncol=2, loc="lower left")
    axes[1].sharey(axes[0])

    rows = []

    for d in DIMENSIONS:
        u = uniform[(uniform.dimensions == d) & uniform.num_points.isin(FIT_SIZES)].sort_values("num_points")
        a = antichain[(antichain.dimensions == d) & antichain.num_points.isin(FIT_SIZES)].sort_values("num_points")
        rows.append(
            (
                d,
                fitted_exponent(u.num_points, u.median_ms),
                fitted_exponent(a.num_points, a.median_ms),
                fitted_exponent(FIT_SIZES, bound(FIT_SIZES, d)),
            )
        )

    rows = np.array(rows)
    right = axes[2]
    right.plot(rows[:, 0], rows[:, 3], color=TEXT_SECONDARY, lw=1.2, label=r"bound $N\,\log^{d-2} N$")
    right.plot(rows[:, 0], rows[:, 2], marker="s", color="#f47230", label="antichain")
    right.plot(rows[:, 0], rows[:, 1], marker="o", color="#257de0", label="uniform")
    right.set_xlabel("dimension d")
    right.set_ylabel(r"fitted exponent $p$ in $t \propto N^p$, $N = 10^3 \ldots 10^5$")
    right.set_title("Growth exponent")
    right.set_ylim(1.0, 2.0)
    right.legend(loc="lower right")

    figure.tight_layout()
    save(figure, "complexity.png")

    for d, u, a, b in rows:
        print(f"d={int(d)}: uniform p={u:.2f} antichain p={a:.2f} bound p={b:.2f}")


if __name__ == "__main__":
    main()

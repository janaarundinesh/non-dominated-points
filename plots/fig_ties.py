"""Running time on inputs with many equal coordinate values.

ties.png  two panels, written from plots/data/tie_benchmark.csv:
  * one tie group on the split coordinate, growing from none to the whole
    input; a rule that fell back to pairwise comparison would turn this
    quadratic, so the MAXIMA2 curves should stay flat;
  * every coordinate drawn from a few values, so ties and duplicates appear on
    all coordinates at once.
"""

import matplotlib.pyplot as plt
import pandas as pd

from common import ALGORITHM_COLOR, TEXT_SECONDARY, TIES_CSV, format_count, require, save, style

SERIES = [
    ("maxima2", 100000, "-", "o"),
    ("maxima2", 10000, "-", "s"),
    ("brute_force", 10000, "-", "D"),
]
LINESTYLE = {5: "-", 10: (0, (4, 2))}


def panel(axis, frame, family):
    data = frame[frame.family == family]

    for algorithm, n, _, marker in SERIES:
        for d in sorted(data.dimensions.unique()):
            rows = data[(data.algorithm == algorithm) & (data.num_points == n) & (data.dimensions == d)].sort_values("parameter")

            if rows.empty:
                continue

            name = "MAXIMA2" if algorithm == "maxima2" else "brute force"
            color = ALGORITHM_COLOR[algorithm]
            fill = color if n == 100000 or algorithm == "brute_force" else "white"
            axis.plot(
                rows.parameter,
                rows.median_ms,
                ls=LINESTYLE.get(d, "-"),
                marker=marker,
                color=color,
                markerfacecolor=fill,
                label=f"{name}, {d}D, N = {format_count(n)}",
            )

    axis.set_yscale("log")
    axis.set_ylabel("time (ms)")


def check(frame):
    pairs = frame.pivot_table(index=["family", "parameter", "dimensions", "num_points"], columns="algorithm", values="maxima")

    if "brute_force" in pairs:
        both = pairs.dropna()
        mismatch = both[both.maxima2 != both.brute_force]

        if not mismatch.empty:
            raise SystemExit("MAXIMA2 and brute force disagree on:\n" + mismatch.to_string())

        print(f"maxima counts agree on all {len(both)} configurations measured with both algorithms")


def main():
    require(TIES_CSV)
    style()
    frame = pd.read_csv(TIES_CSV)
    check(frame)

    figure, (left, right) = plt.subplots(1, 2, figsize=(10, 4.0), sharey=True)

    panel(left, frame, "block")
    left.set_xlabel("points tied on the split coordinate (%)")
    left.set_title("One tie group straddling the median")

    panel(right, frame, "grid")
    right.set_xscale("log", base=2)
    right.set_xlabel("distinct values per coordinate")
    right.set_title("Few distinct values on every coordinate")
    right.set_ylabel("")

    handles, labels = left.get_legend_handles_labels()
    figure.legend(handles, labels, loc="upper center", ncol=3, bbox_to_anchor=(0.5, 1.1), fontsize=7.5)
    figure.text(0.5, -0.02, "Solid: 5D, dashed: 10D. Brute force is measured up to 10 000 points.", ha="center", color=TEXT_SECONDARY, fontsize=8)
    figure.tight_layout()
    save(figure, "ties.png")


if __name__ == "__main__":
    main()

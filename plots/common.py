"""Paths, loaders, colours and the theory curves shared by the figure scripts."""

import os
from pathlib import Path

import matplotlib

matplotlib.use("Agg")

import matplotlib.pyplot as plt
import numpy as np
import pandas as pd
from matplotlib.ticker import LogLocator, NullFormatter, ScalarFormatter


PLOTS_DIR = Path(__file__).resolve().parent
PROJECT_DIR = PLOTS_DIR.parent

# NDP_DATA_ROOT points the figures at another copy of the measurements, laid
# out like the repository (results/ and plots/data/), for example the files
# downloaded from the cluster. The figures then go to <root>/figures, so they
# never overwrite the ones made from this machine's measurements.
if os.environ.get("NDP_DATA_ROOT"):
    DATA_ROOT = Path(os.environ["NDP_DATA_ROOT"]).resolve()
    RESULTS_DIR = DATA_ROOT / "results"
    DATA_DIR = DATA_ROOT / "plots" / "data"
    FIGURES_DIR = DATA_ROOT / "figures"
else:
    RESULTS_DIR = PROJECT_DIR / "results"
    DATA_DIR = PLOTS_DIR / "data"
    FIGURES_DIR = PLOTS_DIR / "figures"

MAXIMA_CSV = RESULTS_DIR / "maxima_benchmark.csv"
BRUTE_FORCE_CSV = RESULTS_DIR / "brute_force_benchmark.csv"
MPI_SUMMARY_CSV = RESULTS_DIR / "mpi_marry_go_round_benchmark.csv"
MPI_TIMING_CSV = DATA_DIR / "mpi_marry_go_round_timing.csv"
LARGE_CSV = DATA_DIR / "memory_and_large_n.csv"
ANTICHAIN_CSV = DATA_DIR / "worst_case_all_maxima.csv"
ANTICHAIN_MPI_CSV = DATA_DIR / "worst_case_mpi_scaling.csv"
VARIANCE_CSV = DATA_DIR / "dataset_variance.csv"
TIES_CSV = DATA_DIR / "tie_benchmark.csv"
DC_SEQUENTIAL_CSV = DATA_DIR / "mpi_dnc_sequential.csv"

DIMENSIONS = [5, 6, 7, 8, 9, 10]

TEXT = "#191919"
TEXT_SECONDARY = "#666666"
GRID = "#e6e6e6"
NEUTRAL = "#9c9c9c"

# Categorical order, validated for adjacent-pair colour-vision separation.
CATEGORICAL = ["#257de0", "#f47230", "#00b894", "#f2a600", "#ee7fac", "#008a17", "#6a4ce2"]

DIMENSION_COLOR = dict(zip(DIMENSIONS, CATEGORICAL))
DIMENSION_MARKER = dict(zip(DIMENSIONS, ["o", "s", "^", "D", "v", "P"]))

ALGORITHM_COLOR = {
    "maxima2": CATEGORICAL[0],
    "brute_force": CATEGORICAL[1],
    "mpi": CATEGORICAL[2],
}
ALGORITHM_LABEL = {
    "maxima2": "MAXIMA2 (sequential)",
    "brute_force": "brute force (sequential)",
    "mpi": "MPI marry-go-round",
}

PHASES = [
    ("local", "local brute force"),
    ("crossfilter", "cross-filter"),
    ("communication", "exchange"),
    ("barrier", "barrier wait"),
    ("scatter", "scatter"),
    ("gather", "gather"),
    ("other", "buffer copies"),
]
PHASE_COLOR = dict(zip([key for key, _ in PHASES], CATEGORICAL))

# Eight slots: the validated order above plus the eighth hue of the same set.
CATEGORICAL_8 = CATEGORICAL + ["#ec4647"]

DC_PHASES = [
    ("local", "local MAXIMA2"),
    ("filter", "filter (merge)"),
    ("communication", "exchange"),
    ("barrier", "barrier wait"),
    ("scatter", "scatter"),
    ("gather", "gather"),
    ("other", "buffer copies"),
    ("sort", "sort on rank 0"),
]
DC_PHASE_COLOR = dict(zip([key for key, _ in DC_PHASES], CATEGORICAL_8))

DC_PROGRAMS = {
    "tree": ("mpi_dnc_tree", "DnC tree (1)", CATEGORICAL[0]),
    "allgather": ("mpi_dnc_allgather", "DnC all-gather (2)", CATEGORICAL[1]),
    "rotation": ("mpi_dnc_rotation", "DnC rotation (3)", CATEGORICAL[6]),
}
MARRY_GO_ROUND_COLOR = CATEGORICAL[2]
SEQUENTIAL_STYLE = {"color": TEXT, "lw": 1.1, "ls": (0, (5, 3))}


def style():
    plt.rcParams.update(
        {
            "figure.dpi": 110,
            "savefig.dpi": 200,
            "font.size": 9,
            "axes.titlesize": 10,
            "axes.labelsize": 9,
            "axes.edgecolor": NEUTRAL,
            "axes.labelcolor": TEXT,
            "axes.linewidth": 0.6,
            "axes.spines.top": False,
            "axes.spines.right": False,
            "axes.grid": True,
            "axes.axisbelow": True,
            "grid.color": GRID,
            "grid.linewidth": 0.6,
            "grid.linestyle": "-",
            "xtick.color": TEXT_SECONDARY,
            "ytick.color": TEXT_SECONDARY,
            "xtick.labelcolor": TEXT,
            "ytick.labelcolor": TEXT,
            "text.color": TEXT,
            "legend.frameon": False,
            "legend.fontsize": 8,
            "lines.linewidth": 1.6,
            "lines.markersize": 4.5,
        }
    )


def plain_log_axis(axis):
    """Log y axis labelled at 1, 2 and 5 times powers of ten, in plain numbers,
    so that even a narrow range shows a few readable values."""
    axis.set_yscale("log")
    axis.yaxis.set_major_locator(LogLocator(base=10, subs=(1.0, 2.0, 5.0)))
    axis.yaxis.set_major_formatter(ScalarFormatter())
    axis.yaxis.set_minor_formatter(NullFormatter())


def require(*paths):
    missing = [str(path) for path in paths if not Path(path).exists()]

    if missing:
        raise SystemExit(
            "Missing measurement data: " + ", ".join(missing) + "\n"
            "Run the sweep scripts in scripts/ first (see README)."
        )


def save(figure, name):
    FIGURES_DIR.mkdir(parents=True, exist_ok=True)
    path = FIGURES_DIR / name
    figure.savefig(path, bbox_inches="tight", facecolor="white")
    plt.close(figure)
    print(f"wrote {path}")


def label_end(axis, x, y, text, color=TEXT):
    """Direct label just right of the last point of a line."""
    axis.annotate(
        text,
        (x, y),
        xytext=(4, 0),
        textcoords="offset points",
        va="center",
        fontsize=7.5,
        color=color,
    )


def load_serial():
    """MAXIMA2 and brute force on the uniform datasets, times in ms."""
    require(MAXIMA_CSV, BRUTE_FORCE_CSV)
    frames = []

    for path, algorithm in ((MAXIMA_CSV, "maxima2"), (BRUTE_FORCE_CSV, "brute_force")):
        frame = pd.read_csv(path)
        frame["algorithm"] = algorithm

        for column in ("execution_time", "min_execution_time", "max_execution_time"):
            frame[column.replace("execution_time", "ms")] = frame[column] / 1000.0

        frames.append(frame.rename(columns={"num_non_dominated_points": "maxima"}))

    serial = pd.concat(frames, ignore_index=True)

    return serial.rename(columns={"ms": "median_ms"})[
        ["dimensions", "num_points", "algorithm", "median_ms", "min_ms", "max_ms", "maxima"]
    ]


def load_large():
    require(LARGE_CSV)
    frame = pd.read_csv(LARGE_CSV)

    # Several runs of one configuration would be an error of the sweep; keep the
    # last so a figure never averages two generations.
    return frame.groupby(["dimensions", "num_points"], as_index=False).last()


def load_antichain():
    require(ANTICHAIN_CSV)

    return pd.read_csv(ANTICHAIN_CSV)


def load_mpi_summary():
    """Median wall time over the repetitions of each (d, N, P), in ms."""
    require(MPI_SUMMARY_CSV)
    frame = pd.read_csv(MPI_SUMMARY_CSV)
    frame["ms"] = frame["execution_time"] * 1000.0

    return frame.groupby(["dimensions", "num_points", "num_processes"], as_index=False).agg(
        median_ms=("ms", "median"),
        min_ms=("ms", "min"),
        max_ms=("ms", "max"),
        maxima=("num_non_dominated_points", "max"),
        repetitions=("ms", "size"),
    )


def load_mpi_timing():
    """For each (d, N, P), the repetition with the median wall time, in ms.

    Taking one whole run instead of the median of each phase keeps the phases
    adding up to the total.
    """
    require(MPI_TIMING_CSV)
    frame = pd.read_csv(MPI_TIMING_CSV)
    columns = ["total"] + [key for key, _ in PHASES]

    for column in columns:
        frame[column] = frame[column + "_s"] * 1000.0

    def median_run(group):
        ordered = group.sort_values("total")

        return ordered.iloc[(len(ordered) - 1) // 2]

    keys = ["dimensions", "num_points", "num_processes"]
    runs = [median_run(group) for _, group in frame.groupby(keys)]

    return pd.DataFrame(runs)[keys + columns].reset_index(drop=True)


def load_antichain_mpi():
    require(ANTICHAIN_MPI_CSV)
    frame = pd.read_csv(ANTICHAIN_MPI_CSV)

    return frame.rename(
        columns={
            "median_total_ms": "total",
            "median_local_ms": "local",
            "median_crossfilter_ms": "crossfilter",
            "median_communication_ms": "communication",
            "median_barrier_ms": "barrier",
            "median_scatter_ms": "scatter",
            "median_gather_ms": "gather",
            "median_other_ms": "other",
        }
    )


def load_timing_file(path, phase_keys):
    """One MPI timing CSV: for each (d, N, P) the repetition with the median
    wall time, in ms, plus the fastest and slowest wall time of all
    repetitions. Taking one whole run keeps its phases adding up to its total."""
    require(path)
    frame = pd.read_csv(path)
    columns = ["total"] + list(phase_keys)

    for column in columns:
        frame[column] = frame[column + "_s"] * 1000.0

    keys = ["dimensions", "num_points", "num_processes"]
    rows = []

    for _, group in frame.groupby(keys):
        ordered = group.sort_values("total")
        row = ordered.iloc[(len(ordered) - 1) // 2].copy()
        row["min_total"] = ordered.total.min()
        row["max_total"] = ordered.total.max()
        row["repetitions"] = len(ordered)
        rows.append(row)

    result = pd.DataFrame(rows).reset_index(drop=True)

    for key in keys + ["maxima", "repetitions"]:
        result[key] = result[key].astype(int)

    return result


def load_dc_timing(program, directory=DATA_DIR):
    """Distributed MAXIMA2 runs, as load_timing_file returns them."""
    path = Path(directory) / f"{DC_PROGRAMS[program][0]}_timing.csv"
    result = load_timing_file(path, [key for key, _ in DC_PHASES])

    for key in ["local_maxima", "exchanged_points"]:
        result[key] = result[key].astype(int)

    if "filter_imbalance" not in result.columns:
        result["filter_imbalance"] = np.nan

    return result


def load_dc_antichain(program):
    path = DATA_DIR / f"worst_case_{DC_PROGRAMS[program][0]}_scaling.csv"
    require(path)
    frame = pd.read_csv(path)

    return frame.rename(columns={"median_total_ms": "total"})


def sequential_reference():
    """The sequential MAXIMA2 to compare the distributed versions with: the run
    that mpi_dnc_sweep.sh makes in the same session if it is there, else the
    serial suite."""
    reference = sequential_maxima2()

    if DC_SEQUENTIAL_CSV.exists():
        same_session = pd.read_csv(DC_SEQUENTIAL_CSV)
        reference.update(same_session.set_index(["dimensions", "num_points"]).median_ms.to_dict())

    return reference


def sequential_maxima2():
    """Sequential MAXIMA2 on the uniform datasets, 10^6 included, in ms."""
    serial = load_serial()
    m2 = serial[serial.algorithm == "maxima2"][["dimensions", "num_points", "median_ms"]]
    large = load_large()[["dimensions", "num_points", "median_ms"]]
    both = pd.concat([m2, large[large.num_points > m2.num_points.max()]])

    return both.set_index(["dimensions", "num_points"]).median_ms.to_dict()


def expected_maxima(dimensions, sizes):
    """Expected number of maxima of n i.i.d. points with continuous coordinates.

    A_1(n) = 1 and A_k(n) = sum_{i<=n} A_{k-1}(i) / i, which is exact for any
    product distribution with distinct values.
    """
    sizes = np.asarray(sizes, dtype=int)
    top = int(sizes.max())
    index = np.arange(1, top + 1, dtype=float)
    a = np.ones(top)

    for _ in range(2, dimensions + 1):
        a = np.cumsum(a / index)

    return a[sizes - 1]


def bound(n, dimensions):
    """N log2^(d-2) N, the Preparata-Shamos bound for MAXIMA2."""
    n = np.asarray(n, dtype=float)

    return n * np.log2(n) ** (dimensions - 2)


def fitted_exponent(n, t):
    """Least-squares slope of log t against log n."""
    return float(np.polyfit(np.log(np.asarray(n, float)), np.log(np.asarray(t, float)), 1)[0])


def format_count(value):
    value = int(value)

    if value >= 1000000 and value % 1000000 == 0:
        return f"{value // 1000000}M"

    if value >= 1000 and value % 1000 == 0:
        return f"{value // 1000}k"

    return str(value)

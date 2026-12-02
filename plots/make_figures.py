"""Regenerates every figure in plots/figures/ from the measurement files.

    python3 plots/make_figures.py

With NDP_DATA_ROOT set (see common.py) the figures are made from that copy of
the measurements instead. A figure whose measurements are missing there is
skipped with a note, so a partial campaign still gives the figures it can.
The sequential figures need all six dimensions, 5D to 10D, as the serial sweep
measures them by default.
"""

import fig_algorithms
import fig_comparison
import fig_complexity
import fig_memory
import fig_mpi
import fig_mpi_maxima2
import fig_output
import fig_serial
import fig_ties
import fig_worst_case


def main():
    skipped = []

    for module in (fig_algorithms, fig_serial, fig_complexity, fig_output, fig_memory, fig_worst_case, fig_ties, fig_mpi, fig_mpi_maxima2, fig_comparison):
        try:
            module.main()
        except SystemExit as missing:
            skipped.append(module.__name__)
            print(f"skipped {module.__name__}: {missing}")
        except (KeyError, IndexError, ValueError) as incomplete:
            # The sequential figures compare all six dimensions, 5D to 10D,
            # and the MPI figures 5D with 10D; a campaign run with fewer DIMS
            # lacks some of them.
            skipped.append(module.__name__)
            print(f"skipped {module.__name__}: the measurements do not cover every dimension or size it shows ({type(incomplete).__name__}: {incomplete})")

    if skipped:
        print("skipped: " + ", ".join(skipped))


if __name__ == "__main__":
    main()

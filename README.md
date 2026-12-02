# Non-Dominated Points (Maxima of a Point Set)

A C++17 implementation and experimental study of the **maxima-of-a-point-set problem**: given N points in d-dimensional space, find all points that are not dominated by any other point (the "non-dominated" or "Pareto-optimal" points).

The project implements the divide-and-conquer **MAXIMA2** algorithm and its **FILTER** merge-step subroutine, following the classical treatment of the maxima problem in computational geometry (Preparata & Shamos, *Computational Geometry: An Introduction*), and benchmarks it against a brute-force baseline. Five MPI programs solve the same problem in parallel: two distributed versions of MAXIMA2, and three strategies that distribute the brute-force computation.

---

## Project Overview

Given a set $S$ of $N$ points in $E^d$, a point $p$ **dominates** a point $q$ if $p$ is greater than or equal to $q$ in every coordinate, with strict inequality in at least one. A point is a **maximum** of $S$ if no other point in $S$ dominates it. The maxima problem asks for all such points.

This project investigates:

- Dominance relations between points
- Divide-and-conquer computation of maxima (`MAXIMA2`)
- The recursive `FILTER` merge routine and its 2D sweep base case (`FILTER2`)
- A brute-force $O(N^2 d)$ baseline for correctness and performance comparison
- Empirical runtime behavior across dimension and input size
- Validation against hand-constructed test datasets and a randomized differential test
- Distributed MAXIMA2 with MPI: a pairwise merge tree and a one-round slab filter
- Distributed brute force with MPI (ring, fan-in/fan-out, marry-go-round)

---

## Repository Structure

```text
non-dominated-points/
│
├── src/
│   ├── main.cpp               # Benchmark driver: MAXIMA2 suite
│   ├── main_bruteforce.cpp    # Benchmark driver: brute-force suite
│   ├── benchmark_runner.cpp   # Shared timing loop and suite runner
│   ├── benchmark.cpp          # CSV row writer (one row per configuration)
│   ├── dataset.cpp            # Dataset loader shared by drivers and tools
│   ├── antichain.cpp          # Worst-case input: every point maximal
│   ├── point_set.cpp          # Point set validation (dimension consistency)
│   ├── sorting.cpp            # Sorting and the linear merge by one coordinate
│   ├── maxima2.cpp            # MAXIMA2 divide-and-conquer algorithm
│   ├── brute_force_maxima.cpp # Brute-force O(N^2) maxima
│   ├── filter.cpp             # FILTER / FILTER2 merge step
│   ├── partition.cpp          # Stable median partition of V for FILTER
│   ├── split_u.cpp            # Stable threshold split of U for FILTER
│   ├── threshold.cpp          # Threshold extraction from V1
│   ├── tie_inputs.cpp         # Tie-heavy input generator (benchmark, MPI tests)
│   └── print.cpp              # Console output helper
│
├── include/                   # Headers; dominance.hpp holds the inline dominance predicates
│
├── mpi_src/
│   ├── mpi_ring_method.cpp            # Ring / round-robin implementation
│   ├── mpi_fan_in_out.cpp             # Fan-out / reduction-tree implementation
│   ├── mpi_marry_go_round_method.cpp  # Marry-go-round implementation
│   ├── MPI_DnC_Tree.cpp               # Distributed MAXIMA2, method 1: pairwise merge tree
│   ├── MPI_DnC_AllGather.cpp          # Distributed MAXIMA2, method 2: one all-gather + one filter round
│   ├── MPI_DnC_Rotation.cpp           # Distributed MAXIMA2, method 3: slabs rotate, lower filtered against higher
│   ├── MPI_DnC_Common.hpp             # Slabs, merge filter, reporting and --verify for all three
│   ├── mpi_items.hpp                  # Flat-buffer conversions shared by the MPI programs
│   └── mpi_benchmark.hpp              # Phase timing and CSV output shared by the MPI programs
│
├── DataSets/                  # Generated benchmark inputs, grouped by dimension (5D-10D)
│
├── validation/
│   ├── validator.cpp          # Loads hand-crafted test datasets
│   ├── validation_main.cpp    # Runs MAXIMA2 against expected output (16 test cases)
│   ├── differential_test.cpp  # Randomized MAXIMA2 vs brute-force comparison
│   ├── dominance_test.cpp     # Dominance and weak dominance on their own
│   ├── edge_case_test.cpp     # Empty, single-point, duplicate, tie-group and 1D inputs
│   ├── partition_filter_test.cpp # PartitionV / SplitU / merge / FILTER contracts
│   ├── tie_test.cpp           # Tie-heavy inputs against brute force, with a time bound
│   ├── dataset_test.cpp       # Loader refusal paths
│   ├── benchmark_csv_test.cpp # CSV upsert and missing-dataset handling
│   ├── antichain_test.cpp     # The worst-case generator is an antichain
│   └── test_datasets/         # Test1.txt .. Test16.txt, MPI_Test.txt
│
├── plots/
│   ├── make_figures.py        # Regenerates every figure below
│   ├── common.py              # Paths, loaders, colours, theory curves
│   ├── fig_algorithms.py      # algorithm_*.png: how each parallel program works, at P = 8
│   ├── fig_serial.py          # serial_runtime.png, serial_speedup.png
│   ├── fig_complexity.py      # complexity.png (growth against the bound)
│   ├── fig_output.py          # output_size.png, dataset_variance.png
│   ├── fig_memory.py          # memory.png
│   ├── fig_worst_case.py      # worst_case.png (antichain against uniform)
│   ├── fig_ties.py            # ties.png
│   ├── fig_mpi.py             # mpi_scaling.png, mpi_phases.png, mpi_worst_case.png
│   ├── fig_mpi_dnc.py         # mpi_dnc_*.png (the distributed MAXIMA2)
│   ├── fig_cluster.py         # cluster_placement_*.png (one node against several)
│   ├── fig_comparison.py      # comparison_*.png (all six methods on the same inputs)
│   ├── data/                  # Measurement inputs for the figures (generated, not tracked)
│   └── figures/               # Output plots
│
├── results/                   # Benchmark CSVs (generated, not tracked)
├── tools/large_benchmark.cpp  # Million-point and peak-memory measurements
├── tools/sequential_benchmark.cpp  # Either sequential algorithm on one dataset file
├── tools/worst_case_benchmark.cpp  # Antichain timings (every point maximal)
├── tools/antichain_dataset.cpp     # Writes the antichain as a dataset file for the MPI programs
├── tools/tie_benchmark.cpp    # Timings on tie-heavy inputs, both algorithms
├── tools/tie_dataset.cpp      # Writes a tie-heavy input as a dataset file
├── scripts/serial_sweep.sh    # Sequential suite, million-point and memory runs
├── scripts/mpi_marry_go.sh    # Marry-go-round over process counts
├── scripts/mpi_ring_fan_sweep.sh # Ring and fan-in/fan-out over process counts
├── scripts/mpi_placement_sweep.sh # Packed against spread over nodes (multi-node jobs)
├── scripts/mpi_timing_sweep.sh   # Phase breakdown of the marry-go-round
├── scripts/mpi_dnc_sweep.sh   # The three distributed MAXIMA2 versions over process counts
├── scripts/comparison_sweep.sh   # All six methods on the same inputs, in one session
├── scripts/worst_case_sweep.sh   # Antichain sweep, both sequential algorithms
├── scripts/worst_case_mpi_sweep.py  # An MPI program on the antichain, per process count
├── scripts/tie_sweep.sh       # Tie-heavy inputs
├── scripts/dataset_variance.sh   # MAXIMA2 on freshly generated datasets (seeds)
├── scripts/create_testcases.py   # Generates DataSets/ (5D-10D, Test1-Test7)
├── jobs/                      # SLURM job scripts for the cluster (see CLUSTER.md)
├── CLUSTER.md                 # Building, running and collecting results on the cluster
├── comparison_report.pdf      # The six methods compared, and why each is slow or fast (source: .tex)
├── Thesis_Report.pdf
├── CMakeLists.txt
└── README.md
```

---

## Implemented Concepts

### 1. Dominance Relation

Point $p$ dominates point $q$ if:

```text
p[i] >= q[i]   for all coordinates i
p[i] >  q[i]   for at least one coordinate i
```

A point that is dominated by any other point can never be a maximum and is discarded. Exact duplicates do not dominate each other, so a point that occurs twice contributes two maxima.

Points are stored as `Item` (a coordinate vector), and a `PointSet` carries its dimension together with the points. Algorithms that index coordinates accept a `PointSet` and validate it, so a dimension that does not match the data is rejected with `std::invalid_argument` instead of reading out of bounds.

### 2. Random Point Generation

[`scripts/create_testcases.py`](scripts/create_testcases.py) writes the benchmark inputs: `N` points with `D` coordinates, each drawn uniformly from `[0, 1]` and rounded to six decimals for storage. Every dimension directory contains `Test1` … `Test7` with 50, 100, 500, 1 000, 10 000, 100 000 and 1 000 000 points respectively.

The datasets are not tracked, so a fresh clone regenerates them from the repository root. A full run writes about 430 MB (the largest file is `10D_Data/Test7.txt` at 90 MB) and takes a few minutes:

```bash
python3 scripts/create_testcases.py            # all of 5D-10D, Test1-Test7
python3 scripts/create_testcases.py --dimensions 5 --points 50 100   # a quick subset
python3 scripts/create_testcases.py --seed 7   # reproducible values
```

### 3. Brute-Force Maxima

`BruteForceMaxima(pointSet)` checks every point against every other point directly ($O(N^2 d)$) and keeps the ones that are never dominated. It stops comparing a point at its first dominator, so on random data, where most points are dominated early, it is much faster than its bound. It is the reference implementation and the performance baseline.

### 4. MAXIMA2 — Divide-and-Conquer Maxima

`MAXIMA2(pointSet)` sorts one working copy of the points by their last coordinate and then recurses:

1. **Split** at the median. Points tied on the split coordinate must stay on one side, otherwise the merge could discard a point that nothing dominates; when the median falls inside a tie group, the split moves to the nearer edge of that group.
2. **Recurse** on both halves, giving `M1` (lower half) and `M2` (upper half).
3. **Merge**: every point of `M2` survives, because it is strictly larger on the split coordinate. A point of `M1` survives only if no point of `M2` weakly dominates it on the other `d-1` coordinates — this is `FILTER`. The survivors and `M2` are then merged in linear time so that the result is ordered by coordinate 1 (the second coordinate; this section numbers coordinates from 0, as the code does), the order `FILTER` needs from its inputs.

Two further cases keep the bound on awkward inputs:

- **A range tied completely on the split coordinate** cannot be split by it, and that coordinate cannot decide dominance between its points. The range is solved as the same problem on the remaining `d-1` coordinates. An earlier version fell back to pairwise comparison here, which made large tie groups quadratic.
- **Ranges of at most 32 points** are solved by pairwise comparison and then sorted by coordinate 1. The cut-off is a constant, so it changes the running time by a constant factor only (`NDP_MAXIMA_SMALL_RANGE`).

The cost is $O(N \log^{d-2} N)$ for $d \ge 3$, the bound of Preparata and Shamos. The recursion works on disjoint ranges of one buffer and compacts each result to the front of its range, so no level allocates a subset; the temporary space for the stable partitions and merges is one workspace of $N$ points and $2N$ keys, allocated once and shared by the whole recursion.

### 5. FILTER — Recursive Merge Step

`FILTER(U, V, d)` computes the subset of `U` that no point of `V` weakly dominates on the first `d` coordinates. Its recursive case:

1. partitions `V` at its median on its last compared coordinate, `d-1` (found by selection, not sorting) into `V1` and `V2`, **stably**, so both halves stay ordered by coordinate 1;
2. splits `U` at the largest value of `V1` on that coordinate, also stably;
3. recurses three ways: `U2` against `V2` and `U1` against `V1` on `d` coordinates, then the survivors of `U1` against `V2` on `d-1` coordinates (the same intersection as filtering both, without materialising two sets);
4. merges the two runs of survivors, and the two halves of `V`, back into coordinate-1 order in linear time.

It bottoms out at `FILTER2`, a linear sweep over the last two coordinates, which is linear only because both inputs arrive sorted by coordinate 1 — the whole recursion keeps that order instead of sorting inside the sweep. Cheap base cases handle `U` or `V` empty, `|V| = 1`, `d = 1`, and small products `|U|·|V| ≤ 1024`, which are compared pairwise (`NDP_FILTER_PAIRWISE_LIMIT`, again a constant factor only). With linear partitions, merges and base case, a call on $n$ points costs $O(n \log^{d-2} n)$. An earlier version sorted inside the partition and inside `FILTER2`, which added a logarithmic factor at every level and made the whole algorithm $O(N \log^{d-1} N)$.

`V` is only reordered, never shortened, because `MAXIMA2` still needs all of `M2` after the merge. `FILTER` uses **weak** dominance because the coordinate it no longer compares already dominates strictly: a point that merely ties on the compared coordinates is dominated.

### 6. Distributed MAXIMA2

All three MPI versions start like the sequential algorithm. Rank 0 sorts the input by the last coordinate and cuts it into slabs of consecutive points; a cut that would separate points with equal last coordinates moves to the nearer edge of their group, so a point of a higher slab is always strictly larger on that coordinate than every point of a lower slab. Every rank computes the maxima of its slabs with the sequential `MAXIMA2`. Merging two slabs is then exactly the merge step of `MAXIMA2`: the lower slab's maxima are filtered against the higher slab's on the other `d-1` coordinates with `FILTER`, and the higher slab's maxima all survive. The three programs differ in how the slabs are combined:

- **`MPI_DnC_Tree` (method 1, merge tree).** One slab per rank, combined in $\lceil \log_2 P \rceil$ levels. At level $s$ a rank that is a multiple of $2s$ receives the maxima of the next $s$ slabs from its partner and filters its own against them. Rank 0 ends with the result. Half the active ranks drop out at each level, and the last merge runs on rank 0 alone.
- **`MPI_DnC_AllGather` (method 2, one filter round).** One `MPI_Allgatherv` gives every rank the maxima of all slabs, and every rank filters its own slab maxima against the maxima of all higher slabs, independently of the others. This is correct because a dominating point that is not itself a slab maximum is dominated by a maximum of its slab, which then dominates as well. Since the lowest slab is filtered against everything and the highest against nothing, the input is cut into $2P$ slabs and rank $r$ owns slabs $r$ and $2P-1-r$, which evens out the filtering work. Rank 0 gathers the survivors. Each rank still filters against nearly all slab maxima, so this phase does not shrink with P.
- **`MPI_DnC_Rotation` (method 3, rotation).** The same $2P$ slabs and the same owners as method 2, but the slab maxima are combined with the rotation of the marry-go-round: rank 0 keeps slab 0 and the others move one place per round, so in $2P-1$ rounds (the first is each rank's own pair) every pair of slabs is held by one rank exactly once. Only the lower slab of a pair is filtered against the higher one; the higher slab cannot be dominated from below and is not checked. Slabs shrink as they travel, and a point may be dropped against a slab that has itself lost points; this is still exact, because a non-maximal slab maximum is dominated by a true maximum in a higher slab, which is never removed and meets its slab in some round. Each rank runs $2P-1$ small filters instead of one large one and holds only two slabs at a time. Rank 0 gathers the survivors.

All three time the run from a barrier after the file has been read to the moment rank 0 holds the result, so the sort is included, as it is in the sequential timing. The phases (sort, scatter, local `MAXIMA2`, filter, exchange, barrier, gather, buffer copies) are those of the rank that finished last and add up to its total. Each program appends to `results/mpi_dnc_{tree,allgather,rotation}_benchmark.csv` and `..._timing.csv`; the timing file also records `filter_imbalance`, the slowest rank's filter time over the mean. All take `--verify`, which makes rank 0 compare its result with a sequential computation after the measurement.

### 7. Validation

Forty-five tests run under CTest. Each has a time bound, so a deadlock or a return of quadratic behaviour shows up as one failed test instead of a run that has to be interrupted.

**Algorithms.** `validator` loads 16 hand-built datasets from `validation/test_datasets/` (input points, dimension and expected maxima) and compares `MAXIMA2`'s output with the expected set, independent of ordering. `differential_test` compares `MAXIMA2` against `BruteForceMaxima` over 13 104 generated cases (dimensions 2–8, point counts 2–40, integer and fractional coordinate ranges chosen to produce ties and duplicates) and checks that inconsistent point sets are rejected. `tie_groups` compares the two on tie-heavy inputs up to 200 000 points, one of them 60 % tied on the split coordinate. All use fixed seeds, so a failure is reproducible.

**Primitives and edge cases.** `dominance_relation` pins down `Dominates` and `WeaklyDominates` on their own, including the rule that a tie is not an improvement, antisymmetry and transitivity — a difference between the two algorithms cannot expose a mistake they share. `edge_cases` covers what the random sweep never generates: the empty set, a single point, exact duplicates, every point in one tie group, a tie group across the median, points tied on two coordinates, one dimension and twelve dimensions, each against a hand-written answer. `partition_filter` states the contracts of `PartitionV`, `SplitU`, the merge and `FILTER` directly: the partitions are stable, `FILTER` returns its ranges ordered by coordinate 1, it removes points that merely tie, never drops a point of `V`, and agrees with a direct computation for `d` = 3 to 6.

**Full recursion.** The size cut-offs mean that small inputs never reach the deep recursion. `differential_test`, `edge_cases`, `partition_filter` and `tie_groups` are therefore built a second time against a copy of the library with both cut-offs disabled (`*_full_recursion`), so every base case of `FILTER` and every tie path of `MAXIMA2` runs on the small, hand-checkable inputs as well.

**Pipeline.** `dataset_loader` covers the loader's refusal paths; `benchmark_pipeline` covers the CSV upsert (one row per configuration, header written once) and the suite's handling of a missing dataset, which must be skipped and reported rather than recorded as a zero timing; `antichain_generator` checks that the worst-case input really is an antichain and that both algorithms return every point.

**Distributed.** The three brute-force MPI programs are run on a fixture with a known answer (4 maxima) at the process counts where the token passing wraps around: `MPI_Marrygomethod` at 1, 2 and 3 ranks, `MPI_Ringmethod` and `MPI_FanInOut` at 2 and 3. Their results are checked by regular expression against the programs' own output, so a program that computes the wrong set fails even though it exits successfully. The two distributed MAXIMA2 programs check more: with `--verify`, rank 0 compares the full result, point by point, with a sequential computation after the timed region. They run on the fixture at 1, 2, 3 and 5 ranks (so some slabs are empty), and on two tie-heavy inputs written by `tie_dataset` at 3 and 8 ranks: one with 60 % of the points tied on the split coordinate, which moves the slab boundaries, and one with three values per coordinate.

```bash
cd build && ctest --output-on-failure
```

### 8. Benchmarking

`Maxima_method` runs `MAXIMA2` and `brute_force` runs `BruteForceMaxima` over the datasets in `DataSets/`, taking the median of ten repetitions per configuration and writing to `results/maxima_benchmark.csv` and `results/brute_force_benchmark.csv` respectively. Both drivers share the same loader and timing code.

Both drivers cover `Test1` through `Test6` (50 to 100 000 points); `Test7` holds 1 000 000 points and is reserved for the parallel experiments, since the quadratic baseline cannot process it. Each configuration occupies exactly one row, so re-running a dimension replaces that dimension's measurements instead of appending duplicates, while other dimensions are preserved. Every row carries the median of the repetitions together with the fastest and slowest one, so plots can show how much a single measurement varies. A dataset that cannot be read is reported and skipped rather than recorded as a zero timing, and the driver then exits with a non-zero status.

`large_benchmark` measures the configurations the drivers cannot cover: the million-point `Test7` datasets and the peak memory needed on top of the input. It handles one dataset per process, so the resident-memory high-water mark belongs to that run alone, and appends a row to the CSV it is given.

`worst_case_benchmark` measures the opposite endpoint to the random datasets: an antichain, where no point dominates another and every point is maximal. It builds the input in memory from integer cuts that all sum to the same constant, so domination is impossible by construction, and it refuses to write a row unless the output really has `N` points. One configuration and one algorithm per process.

`tie_benchmark` times both algorithms on inputs with many equal values: a growing share of points tied on the split coordinate, or every coordinate drawn from a few values. Both algorithms see the same seeded input, so their maxima counts are compared row by row.

All six MPI programs time a run end to end, from a barrier after the file has been read to the moment rank 0 holds the result, and split it into phases (sort, scatter, local work, cross-filter or filter, communication, barrier wait, gather and the remaining buffer copies; the brute-force programs do not sort). The split is taken from the rank that finished last, so its parts add up to the total; each program prints it as one summary line. The marry-go-round program also writes `results/mpi_marry_go_round_timing.csv` with that split per run, the busiest rank's communication, the bytes exchanged and a load-imbalance ratio.

The figure scripts read the CSVs and never time anything themselves; `python3 plots/make_figures.py` writes all of them:

| Figure | Question it answers |
|--------|---------------------|
| `serial_runtime.png` | How do MAXIMA2 and brute force grow with N, per dimension, and how much do repetitions vary? |
| `serial_speedup.png` | How much faster is MAXIMA2, and why does the advantage depend on the share of maxima? |
| `complexity.png` | Does the measured growth stay within $O(N \log^{d-2} N)$, on uniform data and on the antichain? |
| `output_size.png` | Does the number of maxima match its expectation for random points? |
| `dataset_variance.png` | How much does a result depend on the particular random dataset, against repetition noise? |
| `memory.png` | How much memory does a run add, and does it match what the code allocates? |
| `worst_case.png` | What does the antichain, where nothing is pruned, cost each algorithm? |
| `ties.png` | Does MAXIMA2 stay fast when many points share a value? |
| `mpi_scaling.png` | How does the marry-go-round scale, and how many processes does it need to match one core of MAXIMA2? |
| `mpi_phases.png`, `mpi_worst_case.png` | Where does the MPI wall time go as P grows, on uniform data and on the antichain? |
| `mpi_dnc_scaling.png` | How fast are the three distributed MAXIMA2 versions against P, next to the marry-go-round and the sequential MAXIMA2? |
| `mpi_dnc_speedup.png` | What speed-up do they reach over the sequential MAXIMA2, the baseline a parallel program has to beat? |
| `mpi_dnc_phases.png` | Where does their time go? |
| `mpi_dnc_volume.png` | How much does the merge have to handle as P grows, and how evenly is the filter work spread? |
| `mpi_dnc_worst_case.png` | How do all four parallel programs behave on the antichain? |
| `comparison_time.png` | How do all six methods compare on the same inputs, sequential and MPI at P = 8? |
| `comparison_scaling.png` | How does each MPI program's time change with P, next to both sequential programs? |
| `comparison_phases.png`, `comparison_phases_by_p.png` | What makes each MPI program slow: which phase grows, which does not shrink? |
| `comparison_work.png` | Why is brute force slow: is its time proportional to N times the number of maxima? |

The CSVs are machine-dependent and not tracked; regenerate them with the commands in *Reproducing every measurement and figure* below. The comparison of all six methods, and the evidence for why each is slow or fast, is in [comparison_report.pdf](comparison_report.pdf) (source: [comparison_report.tex](comparison_report.tex)).

---

## Build Instructions

### Prerequisites

- C++17-capable compiler (GCC / Clang / MSVC)
- CMake ≥ 3.15
- An MPI implementation (optional; the MPI programs are skipped when it is absent)
- Python 3 with pandas, numpy and matplotlib (for the figures)

### Build

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
```

Relevant CMake options: `NDP_ENABLE_MPI` (default `ON`), `NDP_BUILD_TESTS` (default `ON`), `NDP_SANITIZE` (default `OFF`) and `NDP_WARNINGS_AS_ERRORS` (default `OFF`).

### Executables

| Executable            | Purpose                                                        |
|------------------------|----------------------------------------------------------------|
| `Maxima_method`        | Benchmark suite for `MAXIMA2` over one dimension folder        |
| `brute_force`          | Benchmark suite for the brute-force baseline                   |
| `large_benchmark`      | Million-point and peak-memory measurement (one dataset/process) |
| `sequential_benchmark` | Brute force or MAXIMA2 on one dataset file, for the comparison  |
| `worst_case_benchmark` | Antichain timing for one algorithm and configuration            |
| `antichain_dataset`    | Writes the antichain to a dataset file for the MPI programs     |
| `tie_benchmark`        | Timing on tie-heavy inputs for one algorithm and configuration  |
| `validator`, `differential_test`, `tie_test`, `edge_case_test`, `partition_filter_test`, `dominance_test`, `dataset_test`, `benchmark_csv_test`, `antichain_test` | Test programs, run by CTest (four also as `*_full_recursion`) |
| `MPI_Ringmethod`       | Ring / round-robin distributed maxima                          |
| `MPI_FanInOut`         | Fan-out / reduction-tree distributed maxima                    |
| `MPI_Marrygomethod`    | Marry-go-round distributed maxima                              |
| `MPI_DnC_Tree`         | Distributed MAXIMA2, method 1: pairwise merge tree (`--verify` checks the result) |
| `MPI_DnC_AllGather`    | Distributed MAXIMA2, method 2: one all-gather and one filter round (`--verify` checks the result) |
| `MPI_DnC_Rotation`     | Distributed MAXIMA2, method 3: slabs rotate between ranks (`--verify` checks the result) |
| `tie_dataset`          | Writes a tie-heavy input as a dataset file                      |

### Run

All benchmark paths are relative to the build directory.

```bash
./Maxima_method ../DataSets/5D_Data  # MAXIMA2 benchmark for the 5D datasets
./brute_force ../DataSets/5D_Data    # brute-force benchmark for the same data
ctest --output-on-failure            # the whole suite
```

### Reproducing every measurement and figure

Each sweep is a committed script; none of the CSVs or figures is edited by hand. From the repository root, after building with MPI:

```bash
export FI_PROVIDER=tcp                                  # macOS + MPICH, see below
(cd build && ../scripts/serial_sweep.sh)                # sequential suite, 10^6 points, memory
scripts/worst_case_sweep.sh build/worst_case_benchmark plots/data/worst_case_all_maxima.csv
python3 scripts/worst_case_mpi_sweep.py --mpi-binary build/MPI_Marrygomethod \
        --dataset-tool build/antichain_dataset --processes 8
python3 scripts/worst_case_mpi_sweep.py --mpi-binary build/MPI_Marrygomethod \
        --dataset-tool build/antichain_dataset --processes 1 2 4 10 \
        --dimensions 5 10 --points 10000 100000
(cd build && ../scripts/mpi_timing_sweep.sh)            # MPI phase breakdown
(cd build && NP="1 2 3 4 5 6 7 8 9 10" ../scripts/mpi_marry_go.sh)
(cd build && ../scripts/mpi_dnc_sweep.sh)               # the three distributed MAXIMA2 versions
for v in Tree AllGather Rotation; do                    # ... and on the antichain
  n=mpi_dnc_$(echo $v | tr '[:upper:]' '[:lower:]')
  python3 scripts/worst_case_mpi_sweep.py --mpi-binary build/MPI_DnC_$v \
        --dataset-tool build/antichain_dataset --algorithm $n \
        --scaling-output plots/data/worst_case_${n}_scaling.csv \
        --processes 1 2 4 8 10 --dimensions 5 10 --points 10000 100000
done
scripts/dataset_variance.sh build/large_benchmark       # ten freshly generated datasets per size
scripts/tie_sweep.sh build/tie_benchmark                # tie-heavy inputs
(cd build && ../scripts/comparison_sweep.sh)            # all six methods, one session
python3 plots/make_figures.py                           # every figure in plots/figures/
```

The MPI sweep scripts start each campaign with fresh CSVs and move files from an earlier campaign aside with a time stamp, so one file never mixes two generations of runs.

The MPI programs take a dataset path. Rank 0 reads it with the same loader as the sequential drivers, so a missing, truncated or inconsistent file stops the run with an error instead of being processed as zeros:

```bash
mpiexec -n 4 ./MPI_FanInOut ../DataSets/10D_Data/Test6.txt
```

On macOS with MPICH, the default libfabric provider can hang in `MPI_Finalize` after a program has already printed its result; whether it does depends on how the binary happens to be linked, not on the program. Run with `FI_PROVIDER=tcp` (e.g. `FI_PROVIDER=tcp mpiexec -n 4 ...`) to avoid it. CTest sets this for the MPI tests on macOS.

`scripts/mpi_marry_go.sh` drives the marry-go-round benchmark across process counts and repetitions, and `scripts/mpi_timing_sweep.sh` produces its phase breakdown. Run both from a build directory, since the program writes to `../results/`.

### On the cluster

[CLUSTER.md](CLUSTER.md) explains the whole cycle for a SLURM cluster reached over `ssh`: which files to copy, the job scripts in [`jobs/`](jobs) (build and tests, the sequential baselines, every MPI program on one node, and one node against up to eight nodes at up to 128 processes), how to download the results into `cluster_data/`, and how to make the figures and PDFs from them without touching the local measurements.

---

## Experimental Results

Measured on one machine (Apple M4, 4 performance + 6 efficiency cores, Apple clang 21, `-O3 -DNDEBUG`, MPICH 5.0.1). The CSVs are generated rather than committed, because they depend on the machine and compiler; the figures are in [`plots/figures/`](plots/figures) and the comparison of all six methods, with every caveat, is in [comparison_report.pdf](comparison_report.pdf).

### Sequential

Median of ten repetitions, in milliseconds:

| d | MAXIMA2, 10⁴ | brute force, 10⁴ | ratio | MAXIMA2, 10⁵ | brute force, 10⁵ | ratio | maxima at 10⁵ |
|--:|--:|--:|--:|--:|--:|--:|--:|
| 5 | 4.03 | 30.4 | 7.5× | 42.3 | 689 | 16.3× | 0.8 % |
| 6 | 6.43 | 54.6 | 8.5× | 72.6 | 1 716 | 23.6× | 2.3 % |
| 7 | 10.11 | 95.3 | 9.4× | 129.3 | 3 665 | 28.3× | 5.2 % |
| 8 | 15.91 | 174.1 | 10.9× | 214.2 | 5 829 | 27.2× | 9.0 % |
| 9 | 22.57 | 238.1 | 10.5× | 347.4 | 9 740 | 28.0× | 16.1 % |
| 10 | 28.64 | 287.2 | 10.0× | 525.9 | 14 753 | 28.1× | 25.9 % |

- **Growth.** Between 10³ and 10⁵ points the runtime grows like N^1.10 (5D) to N^1.37 (10D), below the N^1.33 to N^1.89 of the bound over the same range (`complexity.png`).
- **A million points.** 0.48 s in 5D and 7.5 s in 10D. The memory added is 112, 128 and 144 bytes per point, exactly what the implementation allocates (`memory.png`).
- **Worst case.** On an antichain, where every point is maximal, `MAXIMA2` is 2.7–10× slower than on uniform data; its growth exponents (1.34–1.56) follow the bound in 5D and 6D, and the baseline becomes quadratic (`worst_case.png`).
- **Ties.** Large tie groups no longer slow the algorithm down; it gets slightly faster as they grow (`ties.png`).
- **Datasets.** The number of maxima agrees with the exact expectation for random points. Between freshly generated datasets of one size, the runtime varies by 1–4 % (`output_size.png`, `dataset_variance.png`).

### Parallel

- **Marry-go-round (distributed brute force).** It never reaches one core of `MAXIMA2` at up to ten processes. Its speed-up over its own one-process run is superlinear, because each rank's work falls as (N/P)², and it is capped by the cross-filter between the shares (`mpi_scaling.png`, `mpi_phases.png`).
- **Distributed `MAXIMA2` (DnC tree, all-gather, rotation).** All three are faster than the sequential algorithm from two processes on, for 10⁵ points and more. Best speed-up over the sequential `MAXIMA2`, measured in the same session:

| Input | Sequential | Tree (1) | All-gather (2) | Rotation (3) |
|---|--:|--:|--:|--:|
| 5D, 10⁶ | 470 ms | 1.8× at P = 7 | 1.7× at P = 7 | 1.7× at P = 7 |
| 10D, 10⁵ | 523 ms | 2.5× at P = 8 | 2.9× at P = 6 | 3.0× at P = 10 |
| 10D, 10⁶ | 7 386 ms | 3.1× at P = 7 | 3.1× at P = 7 | 3.4× at P = 10 |

  What limits them:
  - the sort on rank 0, which caps the 5D speed-up at about five;
  - in the tree and the all-gather version, merge work that grows with the number of slabs;
  - in the rotation, whose filter shrinks as P grows (0.63 s at two processes, 0.44 s at ten, 10D, 10⁶), the $2P-2$ exchanges, which include waiting for the neighbours' filter and grow to 0.79 s at ten;
  - in all likelihood, the mix of fast and slow cores beyond six ranks.

  On the antichain at eight processes, the all-gather version is 3.4× faster than the sequential `MAXIMA2` in 10D at 10⁵ points and 19× faster than the marry-go-round; the rotation is 3.0× and the tree 2.0× faster than the sequential `MAXIMA2` there (`mpi_dnc_*.png`).

### All six methods on the same inputs

One session, median wall time; the MPI programs at P = 8 (`comparison_time.png`):

| Input | brute force | MAXIMA2 | marry-go-round | tree (1) | all-gather (2) | rotation (3) |
|---|--:|--:|--:|--:|--:|--:|
| 5D, 10⁶ | 13.2 s | 473 ms | 1 532 ms | 267 ms | 276 ms | 276 ms |
| 10D, 10⁵ | 14.8 s | 526 ms | 1 221 ms | 206 ms | 184 ms | 178 ms |
| 10D, 10⁶ | 875 s* | 7.42 s | 52.4 s | 2.29 s | 2.39 s | 2.28 s |

\* One run, 47 % slower than the 595 s of the previous session on the same input.

Brute force costs 5.5 to 8.8 ns per pair of a point and a maximum, so it suffers wherever many points are maximal. The marry-go-round is still brute force on each share, and its cross-filter does not shrink with P. The distributed `MAXIMA2` is limited by the sort and buffer copies on rank 0 in 5D. In 10D the tree and the all-gather are limited by merge work that grows with the number of slabs; the rotation's merge shrinks instead, and it is the fastest on 10⁶ points in 10D (2.16 s at P = 10, against 2.29 s and 2.38 s for the others at their best) (`comparison_phases_by_p.png`, [comparison_report.pdf](comparison_report.pdf)).

The October cluster results were made with the previous code and are kept in `results/archive_old_code/`. New cluster runs are prepared as job scripts; see [CLUSTER.md](CLUSTER.md).

---

## Roadmap

The sequential algorithm reaches its bound; three distributed brute-force programs and three distributed versions of `MAXIMA2` are in place. Open work:

- **The sort on rank 0** of the distributed `MAXIMA2` is its largest sequential part; a parallel sample sort would remove it.
- **The exchanges of the rotation version.** Its filter shrinks with P, but each of its $2P-2$ exchanges waits for the neighbours' filter. Starting the next transfer while the current filter runs (non-blocking send and receive) would hide part of that wait. The all-gather version still sends every slab maximum to every rank.
- **Shared-memory parallelism** (OpenMP tasks for the two recursive calls of `MAXIMA2` and the independent sub-problems of `FILTER`) as a second level beside MPI.
- **The cluster.** The archived cluster run (`results/archive_old_code/`) was made with the previous code. The job scripts in `jobs/` measure all programs again on one node, and compare one node with up to eight nodes at up to 128 processes ([CLUSTER.md](CLUSTER.md)).
- **Central hypothesis**: that the parallel divide-and-conquer version outperforms the parallel brute-force version at scale, so that algorithmic efficiency compounds with parallelism rather than being made irrelevant by it. On one machine with up to ten processes it holds: all three distributed `MAXIMA2` versions are 1.5–23× faster than the marry-go-round ([comparison_report.pdf](comparison_report.pdf)). The cluster runs test it at up to 128 processes.

---

## Author

**Arun Dinesh Jana**
Matrikel-Nr.: 2227229
Bergische Universität Wuppertal

---

## License

See [LICENSE](LICENSE). The project is intended for academic and research purposes.

# Running the benchmarks on the cluster

On the cluster, programs run only as SLURM jobs. The three commands you use there are:

| Command | What it does |
|---|---|
| `sbatch <job script>` | submit a job; prints the job id |
| `squeue -u $USER` | list your queued and running jobs |
| `scancel <job id>` | cancel a job (`scancel -u $USER` cancels all of yours) |

Building, testing and measuring all happen inside the job scripts in [`jobs/`](jobs). The full cycle:

1. Copy the project to the cluster.
2. Build once on the cluster, then submit one job per measurement.
3. Download the results.
4. Make the figures and the PDFs on your own computer.

Replace `<user>@<cluster>` below with your login, as you use it for `ssh`.

---

## 1. Copy the project to the cluster

Run this on **your computer**, from the repository root:

```bash
rsync -av --progress \
    --exclude .git/ --exclude build/ --exclude results/ \
    --exclude plots/data/ --exclude plots/figures/ --exclude cluster_data/ \
    --exclude '__pycache__/' --exclude '*.pdf' --exclude '*.log' \
    ./ <user>@<cluster>:non-dominated-points/
```

This copies exactly what the jobs need:

| Copied | Why |
|---|---|
| `CMakeLists.txt`, `src/`, `include/`, `mpi_src/`, `tools/` | the code, built on the cluster |
| `validation/` | the test suite, run by the build job |
| `scripts/`, `jobs/` | the measurement scripts and the job scripts |
| `DataSets/` (about 430 MB) | the benchmark inputs; they are not in git |

It leaves out your local measurements (`results/`, `plots/data/`), your local build (`build/`), and the figures and PDFs.

**`DataSets/` must be copied, not regenerated.** `scripts/create_testcases.py` draws new random points each time it runs, so the cluster would otherwise measure different inputs from your computer. Later runs of the same `rsync` send only the files that changed.

If `rsync` is not available, `scp` copies the same files:

```bash
ssh <user>@<cluster> mkdir -p non-dominated-points
scp -r CMakeLists.txt src include mpi_src tools validation scripts jobs DataSets \
    <user>@<cluster>:non-dominated-points/
```

---

## 2. Submit the jobs

Log in and go to the repository root. Every job has to be submitted from there.

```bash
ssh <user>@<cluster>
cd non-dominated-points
```

### 2.1 First time only: check the environment

```bash
sbatch jobs/environment.sbatch
```

When it has finished (it no longer appears in `squeue -u $USER`), read its log:

```bash
cat ndp-environment-<job id>.log
```

The log shows:
- the node's processor and number of cores;
- the modules on offer;
- whether `cmake`, a C++ compiler, `mpirun` and `python3` are found after loading `mpi/openmpi/4.1.0`.

**Modules.** The jobs load `mpi/openmpi/4.1.0` by default. If CMake or a newer compiler is a separate module, name all modules when submitting, for example:

```bash
export NDP_MODULES="cmake/3.27 gcc/12 mpi/openmpi/4.1.0"
```

Every job, and `jobs/submit_all.sh`, takes this setting from the shell you submit from. The module names above are examples: copy the real names from the log. The build needs CMake 3.15 or newer and a C++17 compiler.

**Cores per node.** The single-node MPI jobs assume a node has at least 20 cores, as the October runs did. If the log shows more, raise the process counts (see 2.5).

### 2.2 Build once on the cluster

```bash
sbatch jobs/build.sbatch
```

Wait until it has left `squeue -u $USER`, then check the end of its log:

```bash
tail ndp-build-<job id>.log      # ends with "100% tests passed" and "build finished"
```

**Why the cluster builds the programs itself.** A build on your computer cannot be copied over. On a Mac the binaries are macOS programs (Mach-O, compiled for Apple's arm64 processor) and linked against the MPI library installed there. The cluster runs Linux, most likely on x86-64 processors, and has its own MPI (Open MPI). Its programs must be compiled there, against that MPI.

You only build again after changing the code; copy the changed files first (step 1). The binaries stay in `build/` on the cluster, and every measurement job uses them.

### 2.3 Run the measurements, one `sbatch` each

```bash
sbatch jobs/mpi_brute_force.sbatch
sbatch jobs/mpi_maxima2.sbatch
sbatch jobs/mpi_multi_node.sbatch
sbatch jobs/serial.sbatch
sbatch jobs/worst_case_mpi.sbatch    # submit after serial has finished, see below
```

| Job | Nodes | What it measures | Time limit |
|---|---|---|---|
| `build` | 1 | configures and builds in `build/` (Release, `-O3`), runs the 37 tests | 30 min |
| `serial` | 1, exclusive | `MAXIMA2` and brute force on Test1–Test6; `MAXIMA2` up to 10⁶ points with memory; both algorithms on the antichain | 4 h |
| `mpi_brute_force` | 1, exclusive | the marry-go-round phase breakdown; then the marry-go-round, ring and fan-in/fan-out at P = 1–10, 12, 16, 20 | 8 h |
| `mpi_maxima2` | 1, exclusive | both distributed `MAXIMA2` versions at P = 1–10, 12, 16, 20, in 5D and 10D at 10⁴, 10⁵ and 10⁶ points, after a correctness check | 4 h |
| `worst_case_mpi` | 1, exclusive | the three MPI programs on the antichain | 6 h |
| `mpi_multi_node` | 8 × 16 tasks | one node against several nodes, P = 1 … 128 (section 2.4) | 12 h |

Each job refuses to start without the binaries from `build/` or without the datasets, and says which file is missing.

**One rule on order.** `serial` and `worst_case_mpi` both write `plots/data/worst_case_all_maxima.csv`, so do not let them run at the same time. The other jobs write separate files and may run together; each reserves its nodes exclusively, so they never share cores.

**Do not rebuild while measurement jobs are running or waiting.** The build replaces `build/`, and every measurement run must use the same binaries.

Every job writes a log `ndp-<job name>-<job id>.log` in the repository root. Look at a running job with `tail ndp-mpi-maxima2-<job id>.log`.

A repeated job starts its CSVs afresh. The files of the earlier run are renamed with a time stamp, not deleted.

**Shortcut.** `jobs/submit_all.sh` submits the build and then all measurement jobs at once, with SLURM dependencies:
- every measurement job starts only if the build and its tests passed;
- `worst_case_mpi` also waits for `serial`.

Name jobs to submit only those (the build is always included):

```bash
jobs/submit_all.sh
jobs/submit_all.sh mpi_maxima2 mpi_multi_node
```

### 2.4 Single node against several nodes

`jobs/mpi_multi_node.sbatch` asks for 8 nodes with 16 tasks each, which gives 128 slots. It runs every process count of `1 2 4 8 16 32 64 128` in two ways in the same allocation:

- **Packed:** ranks fill one node before the next is used. Up to 16 processes this is a single-node run.
- **Spread:** ranks are dealt round-robin over all 8 nodes, so from P = 2 on, messages cross the network.

Both placements run on the same nodes with the same binaries and inputs, so the difference between them is the cost of the network. At P = 128 every slot is in use and the two placements are the same run.

The job first checks the results of both distributed `MAXIMA2` versions against the sequential algorithm at P = 128, and stops if they differ. It also times the sequential `MAXIMA2` on the same node and records where the ranks actually ran.

Its results go to `results/cluster/multi_node_<job id>/`:

| File | Content |
|---|---|
| `packed/results/*.csv`, `spread/results/*.csv` | every run, with its phase breakdown |
| `placement.csv` | nodes and ranks per node of every placement and process count |
| `sequential.csv` | the sequential `MAXIMA2` on the same inputs |
| `verify.log` | the correctness check |
| `node.txt`, `nodelist.txt` | the hardware and the nodes used |

If the partition has fewer free nodes, or nodes with more cores, keep nodes × tasks per node ≥ 128:

```bash
sbatch --nodes=4 --ntasks-per-node=32 jobs/mpi_multi_node.sbatch
```

### 2.5 Changing what a job measures

Settings are passed with `--export=ALL,...`; the `sbatch` options in a job script can be overridden on the command line. For example:

```bash
# more repetitions and other process counts on one node with 32 cores
sbatch --ntasks=32 --export=ALL,NP="1 2 4 8 16 24 32",REPS=5 jobs/mpi_maxima2.sbatch

# a longer time limit
sbatch --time=24:00:00 jobs/mpi_multi_node.sbatch

# another partition
sbatch --partition=<name> jobs/mpi_maxima2.sbatch
```

| Setting | Meaning |
|---|---|
| `NP` | process counts; the job refuses to start if the largest is above its `--ntasks` |
| `REPS` | repetitions per configuration |
| `DIMS` | dimensions, e.g. `"5 10"` |
| `TESTS` | dataset numbers: Test5 = 10⁴, Test6 = 10⁵, Test7 = 10⁶ points |
| `NDP_MODULES` | modules to load |

### 2.6 When something goes wrong

| What you see | What to do |
|---|---|
| `build/... is missing` | the build has not run or failed; read `ndp-build-<id>.log` |
| with `submit_all.sh`, a job stays in `squeue` with reason `DependencyNeverSatisfied` | the build failed; read `ndp-build-<id>.log`, `scancel` the waiting jobs, fix the cause, submit again |
| `module load ... failed` | wrong module name; see the environment log and set `NDP_MODULES` |
| `cmake not found` | add the CMake module to `NDP_MODULES` |
| `DataSets/... is missing` | copy `DataSets/` again (step 1) |
| `not enough slots` from `mpirun` | `NP` is larger than `--ntasks`; raise `--ntasks` or lower `NP` |
| `DUE TO TIME LIMIT` at the end of a log | resubmit with a larger `--time`, or with fewer `DIMS`/`TESTS` |
| `does not match the sequential MAXIMA2` | a wrong result at that process count; the job stopped before measuring; keep the log |

---

## 3. Download the results

On **your computer**, from the repository root. The cluster data goes into its own folder, `cluster_data/`, so it never overwrites the measurements from your computer:

```bash
mkdir -p cluster_data/plots cluster_data/logs
rsync -av <user>@<cluster>:non-dominated-points/results/ cluster_data/results/
rsync -av <user>@<cluster>:non-dominated-points/plots/data/ cluster_data/plots/data/
rsync -av <user>@<cluster>:'non-dominated-points/ndp-*.log' cluster_data/logs/
```

Without `rsync`:

```bash
scp -r <user>@<cluster>:non-dominated-points/results cluster_data/
scp -r <user>@<cluster>:non-dominated-points/plots/data cluster_data/plots/
scp '<user>@<cluster>:non-dominated-points/ndp-*.log' cluster_data/logs/
```

`cluster_data/` then has the same layout as the repository:
- `results/` holds the CSVs of the serial and single-node MPI jobs, `cluster_node_<job id>.txt` with each node's hardware, and `cluster/multi_node_<job id>/`;
- `plots/data/` holds the timing and antichain CSVs.

Keep the logs: they record the modules, the node and the start and end of every job.

---

## 4. Make the figures and the PDFs

### 4.1 Python for the figures

This needs matplotlib, pandas and numpy once:

```bash
python3 -m pip install --user matplotlib pandas numpy
```

On macOS, the system `/usr/bin/python3` already works if `python3` from Homebrew does not have these packages.

### 4.2 Figures from the cluster runs

```bash
NDP_DATA_ROOT=cluster_data python3 plots/make_figures.py
```

`NDP_DATA_ROOT` makes every figure script read `cluster_data/results/` and `cluster_data/plots/data/`, and write to `cluster_data/figures/`. These figures are the same set as on your computer, but from the cluster measurements:
- the serial runtime, speed-up, complexity, memory and worst-case figures;
- the marry-go-round figures;
- the five `mpi_maxima2_*` figures.

The tie and dataset-variance figures are not measured on the cluster, so they are skipped with a note. A figure is also skipped, with a note, if a job ran with fewer `DIMS` or `TESTS` than the figure shows: the sequential figures need all six dimensions, as the `serial` job measures them by default.

### 4.3 Figures for single node against multi-node

```bash
NDP_DATA_ROOT=cluster_data python3 plots/fig_cluster.py \
    cluster_data/results/cluster/multi_node_<job id>
```

This writes three figures to `cluster_data/figures/`:

| Figure | Question |
|---|---|
| `cluster_placement_scaling.png` | wall time against P for both placements and all three programs, with the sequential `MAXIMA2` of the same cluster; a dotted line marks the largest P that fits on one node |
| `cluster_placement_penalty.png` | spread time / packed time at the same P: above 1, crossing the network costs time |
| `cluster_placement_phases.png` | where the wall time goes in both placements, for the largest input |

The script also prints the best process count of every configuration and the placement table.

### 4.4 Figures from your computer

Without `NDP_DATA_ROOT`, the scripts read `results/` and `plots/data/` and write to `plots/figures/`, as before:

```bash
python3 plots/make_figures.py
```

### 4.5 The PDFs

Both reports are LaTeX. With [Tectonic](https://tectonic-typesetting.github.io), which fetches missing packages by itself:

```bash
tectonic -X compile comparison_report.tex                               # comparison_report.pdf
tectonic -X compile report.tex && mv report.pdf Thesis_Report.pdf      # Thesis_Report.pdf
```

`pdflatex` or `latexmk -pdf` work as well; run them twice so references resolve.

The reports include figures from `plots/figures/`. To show a cluster figure in a report, refer to it by its path, for example:

```latex
\includegraphics[width=\linewidth]{cluster_data/figures/cluster_placement_penalty.png}
```

Then rebuild the PDF. The October cluster results in `results/archive_old_code/` were made with the previous version of the code; compare new cluster runs only with each other and with the sequential runs from the same cluster.

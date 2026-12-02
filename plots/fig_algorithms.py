"""How each parallel program works, drawn for P = 8 processes.

    python3 plots/fig_algorithms.py

algorithm_overview.png        the six programs side by side: local work,
                              merge pattern, rounds and transfers at P = 8.
algorithm_ring.png            ring: tokens of local maxima travel P - 1 hops.
algorithm_fan_in_out.png      fan-out by scatter, fan-in up a binomial tree.
algorithm_marry_go_round.png  2P halves rotate as in a round-robin tournament.
algorithm_dnc_tree.png        DnC tree (1): slabs merged up a tree.
algorithm_dnc_allgather.png   DnC all-gather (2): 2P slabs, one all-gather,
                              one filter round.
algorithm_dnc_rotation.png    DnC rotation (3): 2P slabs rotate as in the
                              marry-go-round, lower filtered against higher.

The diagrams follow the code in mpi_src/. The marry-go-round and rotation
schedules are computed with the same rotation as the programs and checked:
every pair of halves or slabs meets exactly once.
"""

import itertools
import math

import matplotlib.pyplot as plt
from matplotlib.patches import Circle, FancyArrowPatch, FancyBboxPatch, Rectangle

from common import CATEGORICAL_8, GRID, NEUTRAL, TEXT, TEXT_SECONDARY, save, style

P = 8
RANK_COLOR = CATEGORICAL_8
NODE_RADIUS = 0.3
# The diagrams are printed at text width; labels are drawn this much larger
# than the plotting defaults so that they stay readable there.
TEXT_SCALE = 1.35


def blank(axis, title):
    axis.set_aspect("equal")
    axis.axis("off")
    axis.set_title(title, fontsize=10 * TEXT_SCALE, loc="left")


def node(axis, x, y, rank, radius=NODE_RADIUS, label=None, fontsize=9):
    axis.add_patch(Circle((x, y), radius, facecolor="white", edgecolor=RANK_COLOR[rank], lw=2.4, zorder=3))
    axis.text(x, y, str(rank) if label is None else label, ha="center", va="center", fontsize=fontsize * TEXT_SCALE, color=TEXT, fontweight="bold", zorder=4)


def arrow(axis, start, end, color=TEXT_SECONDARY, lw=1.3, shrink=12, style="-|>", rad=0.0, zorder=2, alpha=1.0):
    axis.add_patch(
        FancyArrowPatch(
            start,
            end,
            arrowstyle=style,
            mutation_scale=10,
            color=color,
            lw=lw,
            shrinkA=shrink,
            shrinkB=shrink,
            connectionstyle=f"arc3,rad={rad}",
            zorder=zorder,
            alpha=alpha,
        )
    )


def link(axis, start, end, color=TEXT_SECONDARY, lw=1.6, gap_start=NODE_RADIUS, gap_end=NODE_RADIUS):
    """Arrow from the edge of one shape to the edge of another, so that the
    head stays visible."""
    dx, dy = end[0] - start[0], end[1] - start[1]
    length = math.hypot(dx, dy)
    ux, uy = dx / length, dy / length
    axis.add_patch(
        FancyArrowPatch(
            (start[0] + ux * gap_start, start[1] + uy * gap_start),
            (end[0] - ux * gap_end, end[1] - uy * gap_end),
            arrowstyle="-|>",
            mutation_scale=12,
            color=color,
            lw=lw,
            shrinkA=0,
            shrinkB=0,
            zorder=5,
        )
    )


def box(axis, x, y, width, height, text, edge=NEUTRAL, fill="white", fontsize=8, color=TEXT, lw=1.0):
    axis.add_patch(
        FancyBboxPatch(
            (x - width / 2, y - height / 2),
            width,
            height,
            boxstyle="round,pad=0.02,rounding_size=0.08",
            facecolor=fill,
            edgecolor=edge,
            lw=lw,
            zorder=3,
        )
    )
    axis.text(x, y, text, ha="center", va="center", fontsize=fontsize * TEXT_SCALE, color=color, zorder=4)


def note(axis, x, y, text, fontsize=7.5, ha="center", color=TEXT_SECONDARY, va="center", backed=False):
    background = {"bbox": {"facecolor": "white", "edgecolor": "none", "pad": 1.5}} if backed else {}
    axis.text(x, y, text, ha=ha, va=va, fontsize=fontsize * TEXT_SCALE, color=color, zorder=6, **background)


def scatter_panel(axis, title, local_label, share_label="N/8 points each", slab_colors=False):
    """Rank 0 hands out the input; every rank then works on its own share."""
    blank(axis, title)
    box(axis, 3.5, 3.0, 3.4, 0.55, "rank 0 reads all N points", edge=RANK_COLOR[0], lw=1.6)

    for rank in range(P):
        arrow(axis, (3.5, 2.72), (rank, 1.35), color=RANK_COLOR[rank] if slab_colors else NEUTRAL, lw=1.0, shrink=4)
        node(axis, rank, 1.0, rank)
        box(axis, rank, 0.1, 0.8, 0.42, local_label, fontsize=6.5)

    note(axis, 3.5, 2.15, share_label, backed=True)
    axis.set_xlim(-0.6, 7.6)
    axis.set_ylim(-0.4, 3.5)


def gather_panel(axis, title, label):
    blank(axis, title)

    for rank in range(P):
        node(axis, rank, 2.2, rank)

        if rank:
            arrow(axis, (rank, 1.9), (3.5, 0.85), color=NEUTRAL, lw=1.0, shrink=2)

    box(axis, 3.5, 0.55, 3.4, 0.55, label, edge=RANK_COLOR[0], lw=1.6)
    axis.set_xlim(-0.6, 7.6)
    axis.set_ylim(0.0, 2.8)


def binomial_tree(axis, title, leaf_labels, merge_label, levels_label, group_label):
    """Fan-in over log2 P levels: at step s, rank r with r % 2s == 0 receives
    from rank r + s and merges; the sender stops."""
    blank(axis, title)
    steps = [1, 2, 4]
    y_of = {0: 3.0, 1: 2.0, 2: 1.0, 3: 0.0}
    active = list(range(P))

    for rank in range(P):
        node(axis, rank, y_of[0], rank, label=leaf_labels[rank], fontsize=7.5)

    for level, step in enumerate(steps, start=1):
        receivers = [rank for rank in active if rank % (2 * step) == 0]

        for rank in receivers:
            partner = rank + step
            axis.plot([rank, rank], [y_of[level - 1] - NODE_RADIUS, y_of[level] + NODE_RADIUS], color=RANK_COLOR[rank], lw=1.6, zorder=1)
            link(axis, (partner, y_of[level - 1]), (rank, y_of[level]), color=RANK_COLOR[partner])
            node(axis, rank, y_of[level], rank, label=group_label(rank, 2 * step), fontsize=7)

        transfers = "transfer" if len(receivers) == 1 else "transfers"
        note(axis, 7.9, y_of[level], f"level {level}:\n{len(receivers)} {transfers}", ha="left", fontsize=7)
        active = receivers

    note(axis, 7.9, y_of[0], levels_label, ha="left", fontsize=7)
    note(axis, 3.5, -0.75, merge_label, fontsize=7.5)
    axis.set_xlim(-0.6, 9.6)
    axis.set_ylim(-1.1, 3.5)


# ---------------------------------------------------------------------------
# Ring
# ---------------------------------------------------------------------------


def ring():
    figure, axes = plt.subplots(2, 2, figsize=(12, 10))
    axes = axes.flatten()

    scatter_panel(axes[0], "1. Scatter, then brute force on each share", "local\nmaxima")

    axis = axes[1]
    blank(axis, "2. Tokens travel P - 1 = 7 hops")
    positions = {rank: (math.sin(2 * math.pi * rank / P) * 1.6, math.cos(2 * math.pi * rank / P) * 1.6) for rank in range(P)}

    for rank in range(P):
        arrow(axis, positions[rank], positions[(rank + 1) % P], color=RANK_COLOR[rank], lw=1.8, shrink=30, rad=-0.18)

    for rank, (x, y) in positions.items():
        node(axis, x, y, rank)

    note(axis, 0, 0.25, "each hop:\nsend token to r + 1,\nreceive from r - 1")
    note(axis, 0, -0.55, "both sides filter:\nown maxima and token", fontsize=7)
    axis.set_xlim(-2.2, 2.2)
    axis.set_ylim(-2.3, 2.2)

    axis = axes[2]
    axis.set_title("3. Which token each rank checks", fontsize=10 * TEXT_SCALE, loc="left")
    axis.set_aspect("equal")

    for hop in range(1, P):
        for rank in range(P):
            owner = (rank - hop) % P
            axis.add_patch(Rectangle((rank, P - 1 - hop), 1, 1, facecolor=RANK_COLOR[owner], alpha=0.22, edgecolor="white", lw=1.5))
            axis.text(rank + 0.5, P - 1 - hop + 0.5, str(owner), ha="center", va="center", fontsize=8 * TEXT_SCALE, color=TEXT)

    axis.set_xlim(0, P)
    axis.set_ylim(0, P - 1)
    axis.set_xticks([rank + 0.5 for rank in range(P)])
    axis.set_xticklabels(range(P))
    axis.set_yticks([P - 1 - hop + 0.5 for hop in range(1, P)])
    axis.set_yticklabels(range(1, P))
    axis.set_xlabel("rank r", fontsize=9 * TEXT_SCALE)
    axis.set_ylabel("hop", fontsize=9 * TEXT_SCALE)
    axis.grid(False)
    axis.tick_params(length=0, labelsize=9 * TEXT_SCALE)

    for side in axis.spines.values():
        side.set_visible(False)

    note(axis, P / 2, -1.55, "cell: the rank whose token r holds, (r - hop) mod 8;\nafter 7 hops every rank has met every other share", fontsize=7)

    gather_panel(axes[3], "4. Gather the survivors on rank 0", "maxima of all N points")
    figure.suptitle("Ring (MPI_Ringmethod), P = 8", x=0.01, ha="left", fontsize=14, fontweight="bold")
    figure.tight_layout(rect=(0, 0, 1, 0.965))
    save(figure, "algorithm_ring.png")


# ---------------------------------------------------------------------------
# Fan-in / fan-out
# ---------------------------------------------------------------------------


def fan_in_out():
    figure, axes = plt.subplots(2, 1, figsize=(10, 10), gridspec_kw={"height_ratios": [1.0, 1.25]})

    scatter_panel(axes[0], "1. Fan-out: scatter, then brute force on each share", "local\nmaxima")
    binomial_tree(
        axes[1],
        "2. Fan-in: maxima merged up a binomial tree",
        [str(rank) for rank in range(P)],
        "a receiver merges the two sets of maxima (pairwise dominance test); the sender stops.\n"
        "After log2 8 = 3 steps rank 0 holds the maxima of all N points: no separate gather.",
        "local\nmaxima",
        lambda rank, width: f"{rank}-{rank + width - 1}",
    )

    figure.suptitle("Fan-in / fan-out (MPI_FanInOut), P = 8", x=0.01, ha="left", fontsize=14, fontweight="bold")
    figure.tight_layout(rect=(0, 0, 1, 0.965))
    save(figure, "algorithm_fan_in_out.png")


# ---------------------------------------------------------------------------
# Marry-go-round
# ---------------------------------------------------------------------------


def marry_go_round_schedule():
    """The halves each rank holds after every round, as the program moves them.

    Half 2r is rank r's first half, 2r + 1 its second. Rank 0 sends its second
    half up and keeps its first; every other rank sends its first half up and
    its second half down; the last rank's first half becomes its second.
    """
    first = [2 * rank for rank in range(P)]
    second = [2 * rank + 1 for rank in range(P)]
    rounds = []

    for _ in range(2, 2 * P):
        up = [second[0]] + first[1:]
        new_first = [first[0]] + up[:-1]
        new_second = second[1:] + [first[P - 1]]
        first, second = new_first, new_second
        rounds.append(list(zip(first, second)))

    met = [frozenset(pair) for schedule in rounds for pair in schedule]
    expected = {frozenset(pair) for pair in itertools.combinations(range(2 * P), 2)} - {frozenset((2 * r, 2 * r + 1)) for r in range(P)}

    if len(met) != len(expected) or set(met) != expected:
        raise SystemExit("marry-go-round schedule does not meet every pair exactly once")

    return rounds


def marry_go_round():
    rounds = marry_go_round_schedule()
    figure = plt.figure(figsize=(13, 13))
    grid = figure.add_gridspec(2, 2, height_ratios=[0.8, 1.3])
    axes = [figure.add_subplot(grid[0, 0]), figure.add_subplot(grid[0, 1]), figure.add_subplot(grid[1, :])]

    scatter_panel(axes[0], "1. Scatter, brute force, split into two halves", "halves\n2r, 2r+1")

    axis = axes[1]
    blank(axis, "2. One round: the halves move one place")
    top, bottom = 1.6, 0.0

    for rank in range(P):
        box(axis, rank, top, 0.78, 0.6, f"first\n{2 * rank}" if rank == 0 else "first", edge=RANK_COLOR[rank], fill="#f4f4f4" if rank == 0 else "white", fontsize=7, lw=1.6)
        box(axis, rank, bottom, 0.78, 0.6, "second", edge=RANK_COLOR[rank], fontsize=5.6, lw=1.6)
        note(axis, rank, top + 0.62, f"rank {rank}", fontsize=7.5, color=TEXT)

    for rank in range(1, P - 1):
        link(axis, (rank, top), (rank + 1, top), lw=1.3, gap_start=0.41, gap_end=0.41)

    for rank in range(P - 1, 0, -1):
        link(axis, (rank, bottom), (rank - 1, bottom), lw=1.3, gap_start=0.41, gap_end=0.41)

    link(axis, (0, bottom), (1, top), lw=1.3, gap_start=0.36, gap_end=0.42)
    link(axis, (P - 1, top), (P - 1, bottom), lw=1.3, gap_start=0.32, gap_end=0.32)
    note(axis, 0, top - 0.55, "fixed", fontsize=7)
    note(
        axis,
        3.5,
        -1.25,
        "every rank then filters its two halves against each other, followed by a barrier.\n"
        "2P - 2 = 14 rounds; each round moves 14 halves between neighbouring ranks.",
        fontsize=7.5,
    )
    axis.set_xlim(-0.6, 7.6)
    axis.set_ylim(-1.7, 2.5)

    axis = axes[2]
    axis.set_title("3. The pairs of halves that meet, round by round", fontsize=10 * TEXT_SCALE, loc="left")

    for index, schedule in enumerate(rounds):
        row = len(rounds) - 1 - index

        for rank, (a, b) in enumerate(schedule):
            axis.add_patch(Rectangle((rank, row), 1, 1, facecolor=GRID if index % 2 else "white", edgecolor="white", lw=1.2))
            axis.text(rank + 0.5, row + 0.5, f"{a}·{b}", ha="center", va="center", fontsize=7.5 * TEXT_SCALE, color=TEXT)

    axis.set_xlim(0, P)
    axis.set_ylim(0, len(rounds))
    axis.set_xticks([rank + 0.5 for rank in range(P)])
    axis.set_xticklabels(range(P))
    axis.set_yticks([len(rounds) - 1 - index + 0.5 for index in range(len(rounds))])
    axis.set_yticklabels(range(2, 2 * P))
    axis.set_xlabel("rank", fontsize=9 * TEXT_SCALE)
    axis.set_ylabel("round", fontsize=9 * TEXT_SCALE)
    axis.grid(False)
    axis.tick_params(length=0, labelsize=9 * TEXT_SCALE)

    for side in axis.spines.values():
        side.set_visible(False)

    note(axis, P / 2, -2.2, "half h belongs to rank h // 2. All 112 pairs of halves from different ranks\nmeet exactly once; the two halves of one rank were compared by its brute force.", fontsize=7)

    figure.suptitle("Marry-go-round (MPI_Marrygomethod), P = 8: survivors are gathered on rank 0 at the end", x=0.01, ha="left", fontsize=14, fontweight="bold")
    figure.tight_layout(rect=(0, 0, 1, 0.965))
    save(figure, "algorithm_marry_go_round.png")


# ---------------------------------------------------------------------------
# Distributed MAXIMA2
# ---------------------------------------------------------------------------


def slab_bar(axis, y, owners, labels, height=0.5, width=None):
    count = len(owners)
    width = width or 8.0 / count

    for index, owner in enumerate(owners):
        x = -0.4 + index * width
        axis.add_patch(Rectangle((x, y), width, height, facecolor=RANK_COLOR[owner], alpha=0.3, edgecolor="white", lw=1.5))
        axis.text(x + width / 2, y + height / 2, labels[index], ha="center", va="center", fontsize=7.5 * TEXT_SCALE, color=TEXT)

    return width


def dnc_tree():
    figure, axes = plt.subplots(2, 1, figsize=(10, 10.5), gridspec_kw={"height_ratios": [1.0, 1.25]})

    axis = axes[0]
    blank(axis, "1. Sort by the last coordinate, cut into 8 slabs")
    box(axis, 3.6, 3.35, 3.4, 0.5, "rank 0 sorts all N points by x_d", edge=RANK_COLOR[0], lw=1.6)
    width = slab_bar(axis, 2.2, list(range(P)), [f"S{rank}" for rank in range(P)])
    arrow(axis, (-0.4, 2.0), (7.6, 2.0), color=TEXT_SECONDARY, lw=0.9, shrink=0)
    note(axis, 3.6, 1.8, "last coordinate x_d grows to the right; a cut never splits equal values", fontsize=7, backed=True)

    for rank in range(P):
        arrow(axis, (-0.4 + width * (rank + 0.5), 2.2), (rank, 1.0), color=RANK_COLOR[rank], lw=1.0, shrink=3)
        node(axis, rank, 0.75, rank)
        box(axis, rank, -0.05, 0.8, 0.42, "MAXIMA2\nof S" + str(rank), fontsize=6.3)

    note(axis, 3.6, 2.95, "scatter: slab Sr to rank r", fontsize=7)
    axis.set_xlim(-0.6, 7.8)
    axis.set_ylim(-0.4, 3.7)

    binomial_tree(
        axes[1],
        "2. Merge tree: lower slab filtered against the higher",
        [str(rank) for rank in range(P)],
        "every point of a higher slab is larger in x_d, so a lower slab's maxima are checked against the higher slab's\n"
        "with FILTER on the other d - 1 coordinates, and the higher slab's maxima are kept as they are.\n"
        "After 3 steps rank 0 holds the result; the last merge runs on rank 0 alone.",
        "maxima\nof Sr",
        lambda rank, width: f"S{rank}-{rank + width - 1}",
    )

    figure.suptitle("DnC tree (MPI_DnC_Tree, method 1), P = 8", x=0.01, ha="left", fontsize=14, fontweight="bold")
    figure.tight_layout(rect=(0, 0, 1, 0.965))
    save(figure, "algorithm_dnc_tree.png")


def slab_owner(slab):
    return slab if slab < P else 2 * P - 1 - slab


def two_slabs_per_rank(axis):
    slabs = 2 * P
    blank(axis, "1. Sort, cut into 2P = 16 slabs, two per rank")
    box(axis, 3.6, 3.35, 3.4, 0.5, "rank 0 sorts all N points by x_d", edge=RANK_COLOR[0], lw=1.6)
    width = slab_bar(axis, 2.2, [slab_owner(s) for s in range(slabs)], [str(s) for s in range(slabs)])
    arrow(axis, (-0.4, 2.0), (7.6, 2.0), color=TEXT_SECONDARY, lw=0.9, shrink=0)
    note(axis, 3.6, 1.75, "slab number, coloured by the rank it is scattered to; x_d grows to the right", fontsize=7)

    for rank in range(P):
        node(axis, rank, 0.75, rank)
        box(axis, rank, -0.05, 0.86, 0.42, f"S{rank}, S{slabs - 1 - rank}", fontsize=6.5)

    note(axis, 3.6, -0.6, "rank r owns slabs r and 15 - r and runs MAXIMA2 on each", fontsize=7)
    axis.set_xlim(-0.6, 7.8)
    axis.set_ylim(-0.9, 3.7)


def dnc_allgather():
    slabs = 2 * P
    figure = plt.figure(figsize=(13, 12.5))
    grid = figure.add_gridspec(2, 2, height_ratios=[0.85, 1.25])
    axes = [figure.add_subplot(grid[0, :]), figure.add_subplot(grid[1, 0]), figure.add_subplot(grid[1, 1])]

    two_slabs_per_rank(axes[0])

    axis = axes[1]
    blank(axis, "2. One all-gather of every slab's maxima")
    positions = {rank: (math.sin(2 * math.pi * rank / P) * 1.6, math.cos(2 * math.pi * rank / P) * 1.6) for rank in range(P)}

    for a, b in itertools.combinations(range(P), 2):
        axis.plot(*zip(positions[a], positions[b]), color=NEUTRAL, lw=0.6, alpha=0.6, zorder=1)

    for rank, (x, y) in positions.items():
        node(axis, x, y, rank)

    note(axis, 0, -2.25, "afterwards every rank holds the maxima of all 16 slabs\n(56 transfers); this is the only exchange", fontsize=7)
    axis.set_xlim(-2.2, 2.2)
    axis.set_ylim(-2.7, 2.1)

    axis = axes[2]
    axis.set_title("3. Each slab filtered against every higher slab", fontsize=10 * TEXT_SCALE, loc="left")
    axis.set_aspect("equal")

    for lower in range(slabs):
        row = slabs - 1 - lower

        for higher in range(slabs):
            if higher > lower:
                axis.add_patch(Rectangle((higher, row), 1, 1, facecolor=RANK_COLOR[slab_owner(lower)], alpha=0.3, edgecolor="white", lw=0.8))

    axis.set_xlim(0, slabs)
    axis.set_ylim(0, slabs)
    axis.set_xticks([s + 0.5 for s in range(0, slabs, 3)])
    axis.set_xticklabels(range(0, slabs, 3))
    axis.set_yticks([slabs - 1 - s + 0.5 for s in range(slabs)])
    axis.set_yticklabels([f"{s}  (rank {slab_owner(s)})" for s in range(slabs)], fontsize=6.5 * TEXT_SCALE)
    axis.set_xlabel("higher slab", fontsize=9 * TEXT_SCALE)
    axis.set_ylabel("slab being filtered", fontsize=9 * TEXT_SCALE)
    axis.grid(False)
    axis.tick_params(length=0, labelsize=9 * TEXT_SCALE)

    for side in axis.spines.values():
        side.set_visible(False)

    note(
        axis,
        slabs / 2,
        -3.3,
        "row s: slab s's maxima filtered (FILTER, d - 1 coordinates) against the maxima of slabs s + 1 .. 15.\n"
        "Rank r owns rows r and 15 - r: (15 - r) + r = 15 slab pairs for every rank. Then a gather to rank 0.",
        fontsize=7,
    )

    figure.suptitle("DnC all-gather (MPI_DnC_AllGather, method 2), P = 8", x=0.01, ha="left", fontsize=14, fontweight="bold")
    figure.tight_layout(rect=(0, 0, 1, 0.965))
    save(figure, "algorithm_dnc_allgather.png")


def dnc_rotation_schedule():
    """The slabs each rank holds in every round, as MPI_DnC_Rotation moves
    them. Round 1 is the pair a rank starts with, slabs r and 2P - 1 - r; the
    rotation is the marry-go-round's."""
    first = list(range(P))
    second = [2 * P - 1 - rank for rank in range(P)]
    rounds = [list(zip(first, second))]

    for _ in range(2 * P - 2):
        up = [second[0]] + first[1:]
        new_first = [first[0]] + up[:-1]
        new_second = second[1:] + [first[P - 1]]
        first, second = new_first, new_second
        rounds.append(list(zip(first, second)))

    met = [frozenset(pair) for schedule in rounds for pair in schedule]
    expected = {frozenset(pair) for pair in itertools.combinations(range(2 * P), 2)}

    if len(met) != len(expected) or set(met) != expected:
        raise SystemExit("rotation schedule does not meet every pair of slabs exactly once")

    return rounds


def dnc_rotation():
    rounds = dnc_rotation_schedule()
    figure = plt.figure(figsize=(13, 14.5))
    grid = figure.add_gridspec(2, 2, height_ratios=[0.8, 1.45])
    axes = [figure.add_subplot(grid[0, 0]), figure.add_subplot(grid[0, 1]), figure.add_subplot(grid[1, :])]

    two_slabs_per_rank(axes[0])

    axis = axes[1]
    blank(axis, "2. One round: the slabs move one place")
    top, bottom = 1.6, 0.0

    for rank in range(P):
        box(axis, rank, top, 0.78, 0.6, "S0" if rank == 0 else "first", edge=RANK_COLOR[rank], fill="#f4f4f4" if rank == 0 else "white", fontsize=7, lw=1.6)
        box(axis, rank, bottom, 0.78, 0.6, "second", edge=RANK_COLOR[rank], fontsize=5.6, lw=1.6)
        note(axis, rank, top + 0.62, f"rank {rank}", fontsize=7.5, color=TEXT)

    for rank in range(1, P - 1):
        link(axis, (rank, top), (rank + 1, top), lw=1.3, gap_start=0.41, gap_end=0.41)

    for rank in range(P - 1, 0, -1):
        link(axis, (rank, bottom), (rank - 1, bottom), lw=1.3, gap_start=0.41, gap_end=0.41)

    link(axis, (0, bottom), (1, top), lw=1.3, gap_start=0.36, gap_end=0.42)
    link(axis, (P - 1, top), (P - 1, bottom), lw=1.3, gap_start=0.32, gap_end=0.32)
    note(axis, 0, top - 0.55, "fixed", fontsize=7)
    note(
        axis,
        3.5,
        -1.25,
        "every rank then filters the lower of its two slabs against the higher one (FILTER, d - 1\n"
        "coordinates); the higher slab is not checked. No barrier: each exchange waits only for neighbours.",
        fontsize=7.5,
    )
    axis.set_xlim(-0.6, 7.6)
    axis.set_ylim(-1.7, 2.5)

    axis = axes[2]
    axis.set_title("3. The pairs of slabs that meet, round by round (lower → higher)", fontsize=10 * TEXT_SCALE, loc="left")

    for index, schedule in enumerate(rounds):
        row = len(rounds) - 1 - index

        for rank, (a, b) in enumerate(schedule):
            lower, higher = min(a, b), max(a, b)
            axis.add_patch(Rectangle((rank, row), 1, 1, facecolor=GRID if index % 2 else "white", edgecolor="white", lw=1.2))
            axis.text(rank + 0.5, row + 0.5, f"{lower} → {higher}", ha="center", va="center", fontsize=7.5 * TEXT_SCALE, color=TEXT)

    axis.set_xlim(0, P)
    axis.set_ylim(0, len(rounds))
    axis.set_xticks([rank + 0.5 for rank in range(P)])
    axis.set_xticklabels(range(P))
    axis.set_yticks([len(rounds) - 1 - index + 0.5 for index in range(len(rounds))])
    axis.set_yticklabels(range(1, len(rounds) + 1))
    axis.set_xlabel("rank", fontsize=9 * TEXT_SCALE)
    axis.set_ylabel("round", fontsize=9 * TEXT_SCALE)
    axis.grid(False)
    axis.tick_params(length=0, labelsize=9 * TEXT_SCALE)

    for side in axis.spines.values():
        side.set_visible(False)

    note(
        axis,
        P / 2,
        -2.2,
        "a → b: slab a's maxima are filtered against slab b's, b > a. Round 1 is each rank's own pair; all 120 pairs\n"
        "of the 16 slabs meet exactly once in 2P - 1 = 15 rounds, and every rank does one filter per round.",
        fontsize=7,
    )

    figure.suptitle("DnC rotation (MPI_DnC_Rotation, method 3), P = 8: survivors are gathered on rank 0 at the end", x=0.01, ha="left", fontsize=14, fontweight="bold")
    figure.tight_layout(rect=(0, 0, 1, 0.965))
    save(figure, "algorithm_dnc_rotation.png")


# ---------------------------------------------------------------------------
# Overview
# ---------------------------------------------------------------------------


def overview():
    halves_per_round = 2 * (P - 1)
    rows = [
        ["Ring", "brute force on N/8 points", "token passed to the next rank", f"{P - 1} hops", f"{P * (P - 1)}", "gather"],
        ["Fan-in / fan-out", "brute force on N/8 points", "binomial tree, pairwise merge", "3 steps", f"{P - 1}", "tree ends on rank 0"],
        ["Marry-go-round", "brute force on N/8 points", "2P halves rotate, every pair meets once", f"{2 * P - 2} rounds + barriers", f"{(2 * P - 2) * halves_per_round}", "gather"],
        ["DnC tree (1)", "sort on rank 0; MAXIMA2 on 1 slab", "binomial tree, FILTER lower vs higher", "3 steps", f"{P - 1}", "tree ends on rank 0"],
        ["DnC all-gather (2)", "sort on rank 0; MAXIMA2 on 2 slabs", "all slab maxima to all, one FILTER round", "1 all-gather", f"{P * (P - 1)}", "gather"],
        ["DnC rotation (3)", "sort on rank 0; MAXIMA2 on 2 slabs", "2P slabs rotate, FILTER lower vs higher", f"{2 * P - 2} rounds", f"{(2 * P - 2) * halves_per_round}", "gather"],
    ]
    header = ["program", "local work per rank", "how partial results meet", "rounds at P = 8", "transfers between ranks", "result on rank 0 by"]

    figure, axis = plt.subplots(figsize=(15, 3.3))
    axis.axis("off")
    table = axis.table(cellText=rows, colLabels=header, loc="center", cellLoc="left", colLoc="left", colWidths=[0.15, 0.2, 0.25, 0.13, 0.13, 0.14])
    table.auto_set_font_size(False)
    table.set_fontsize(8.5)
    table.scale(1, 1.7)

    for (row, column), cell in table.get_celld().items():
        cell.set_edgecolor(GRID)

        if row == 0:
            cell.set_text_props(fontweight="bold", color=TEXT)
            cell.set_facecolor("#f4f4f4")

    axis.set_title(
        "The six parallel programs at P = 8. Every program starts with rank 0 reading the input and scattering it; "
        "transfers count rank-to-rank data movements after the scatter.",
        fontsize=9,
        loc="left",
        color=TEXT_SECONDARY,
    )
    figure.tight_layout(rect=(0, 0, 1, 0.965))
    save(figure, "algorithm_overview.png")


def main():
    style()
    overview()
    ring()
    fan_in_out()
    marry_go_round()
    dnc_tree()
    dnc_allgather()
    dnc_rotation()


if __name__ == "__main__":
    main()

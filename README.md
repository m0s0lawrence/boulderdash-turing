# Boulder Dash is Turing-complete

The cave dynamics of *Boulder Dash* (First Star Software, 1984) are Turing-complete, using only three of
the game's elements: fireflies, butterflies and brick wall. This repository holds the construction and
every check behind it: a Rule 110 cellular automaton built inside a cave, out of small groups of flies
that travel together (gliders), still fly pairs that release gliders when struck (springs), structures
that absorb gliders (eaters), and a lone fly racing along a wall at one square per frame (fiber).

One cell of Rule 110 is 60 flies and 98 wall squares, about 340 × 80 squares. Copies of it tile the
plane, and each cell's output becomes an input of three cells in the next generation. Grown from a
single input glider for 200 generations, all 20,700 cells compute exactly what Rule 110 prescribes. Since
Rule 110 is universal (Cook, 2004), so is Boulder Dash on an unbounded cave.

The cave also runs Rule 110's own glider machinery: started from a row that holds three of Rule 110's
gliders, it lets them collide, assembles a glider gun and keeps it firing (`examples/glider_gun/`).

The input row can be part of the cave too. With the *fuse*, each input cell holds a short comb of wall,
and a 1 cell also holds a tap spring. One firefly, the runner, released at the foot of the first input cell,
runs along all the combs and brushes each tap at exactly the moment that cell must fire: the cave is set
up once and then left to run, with nothing injected (`bdturing/fuse.py`).

- Paper: *Boulder Dash is Turing-complete*, S. Hajizadeh and M. S. Lawrence, arXiv:2612.35115:
  https://arxiv.org/abs/2612.35115
- Video: the 200-generation run, from the single approaching glider to the finished pattern, followed by
  the glider-gun run: https://youtu.be/HRq1BEgVNGo

## Caves

`examples/caves/` holds caves in BDCFF format, the format GDash and other Boulder Dash engines read:
one Rule 110 cell computing 0 1 0 -> 1, with its input and output gliders flying in and out along empty lanes;
a small Rule 110 pyramid, four generations grown from a single 1; and a self-starting input row of seven input
cells, lit by a single firefly, with the three generations above it.

## Quick start

You need a C compiler and Python 3 (standard library only).

```sh
make                                   # builds the engine: ./bdsim and bdturing/libflies.so
cd checks
python3 check_engine.py                # the engine against a literal statement of the rules
python3 check_cell.py                  # the cell, in all 8 input cases
python3 find_neighbours.py             # which cells and signal lanes come near a cell
python3 check_noninterference.py       # the cell with all of them, in all 128 combinations
python3 run_rule110.py                 # 30 generations from a single 1 (1 min)
python3 run_rule110.py 100             # 100 generations (22 min)
python3 run_rule110.py 200             # the paper's 200 generations (3.6 h)
```

Each check prints `RESULT PASS` or `RESULT FAIL`.

## What each check establishes

| Claim in the paper | Command (in `checks/`) | Time* |
| --- | --- | --- |
| The C engine follows the fly rules exactly (300 random crowded caves with walls, 60 frames each); the six gliders have the stated periods and displacements | `check_engine.py` | 6 s |
| The persistent C cave used for long runs (2.3) follows the same rules frame for frame, with flies and walls added and removed between runs | `check_world.py` | 2 s |
| ... and a lattice run with it goes through exactly the same states as with the original engine, the whole cave compared every 499 frames | `check_world_lattice.py --row 0001001101111100 --fuse --step 499` | 5 s |
| **Lemma 1, the cell is correct:** in each of the 8 input cases the output glider is present exactly when Rule 110 gives 1, and nothing is left moving except signals on their lanes | `check_cell.py` | 1 s |
| Only 2 other cells and 2 other signal lanes ever come within 6 squares of a cell's footprint | `find_neighbours.py` | 6 s |
| **Lemma 2, cells do not interfere:** a cell with those 2 neighbours, and the 7 signal lanes that feed them or pass nearby each present or absent: in all 128 combinations every cell computes Rule 110 and nothing stray is left near the cell | `check_noninterference.py` | 15 s |
| 100 generations from a single 1: 5,350 cells, all correct | `run_rule110.py 100` | 22 min |
| The paper's run, 200 generations from a single 1: 20,700 cells, all correct | `run_rule110.py 200` | 3.6 h |
| The lazy simulation (structures placed just in time, debris removed) changes nothing | `run_rule110.py 20 --full` | 2 min |
| ... the same, cell for cell, on large rows: a lazy and a full run of the same row compared | `compare_full_lazy.py --row ... --fuse` | see `examples/full_vs_lazy` |
| Any finite starting row works, not just a single 1 | `run_rule110.py --row 0110100111011 --full` | 6 s |
| The glider gun: three Rule 110 gliders collide in the cave and build a gun that fires; 699 generations, 488,601 cells, all correct | `run_rule110.py --row "$(cat ../examples/glider_gun/gun_row.txt)"` | 3.5–4 days before 2.3; less than a day since (not yet timed) |
| **The fuse:** an input row of self-firing input cells, lit by one runner and with nothing injected, gives the same computation, and the runner is swallowed at the end of the row | `run_rule110.py --row 1010001000011000100001000 --fuse` | 10 s |
| ... also with every structure placed from the start | `run_rule110.py --row 1010001000011000100001000 --fuse --full` | 40 s |
| ... and from a single 1, 30 generations | `run_rule110.py 30 --fuse` | 1 min |
| ... and a stretch of the glider-gun row holding all three gliders (237 cells) | see `examples/glider_gun/README.md` | 75 min |
| The glider gun, lit by the fuse | `run_rule110.py --row "$(cat ../examples/glider_gun/gun_row.txt)" --fuse` | about 15 h (estimated from a partial run; about 12 days before 2.3) |

\*Measured on one core of a cloud machine; `check_noninterference.py` uses all cores. `run_rule110.py` with no argument (30 generations) takes about a minute.

## Versions

- **2.5** (December 2026): a threaded cave (`src/world_mt.c`, `World(threads=N)`, `Lattice(..., threads=N)`,
  `run_rule110.py --threads N`). The cave is cut into horizontal bands, one per thread, run as a staggered wave:
  a band starts a frame when the band above has finished it, and starts its last row of blocks when the band
  below has finished its first row of blocks of the frame before. A fly's move reads and writes only its own
  row and the rows next to it, so every pair of moves that could touch a common square still happens in reading
  order, and the result is the same as one thread's, fly for fly (`make check-mt`: random caves and reads;
  `checks/check_threads.py`: whole Rule 110 runs, lazy and full, with 1 to 4 threads). The output gliders are
  read inside the threads' wave, at the end of their frame. Full runs can save checkpoints and carry on from
  them with any number of threads (`--checkpoint FILE`). `examples/glider_gun/run_gun_full.slurm` runs the
  glider-gun row in full mode, every cell placed from the first frame and nothing removed.
- **2.4** (December 2026): the persistent cave stores the cave in small blocks (16 x 4 squares) with a bit mask
  of the flies in each row, and walks only the blocks that hold flies, in reading order. Same rules, same
  results: `check_world.py`, and `check_world_lattice.py` on 1,406 and 5,550 cells of the glider-gun row with the
  fuse (identical caves throughout). About 1.75x faster on large full runs (838,801 flies: 52 instead of 93 ms a
  frame), about 1.2x on the lazy glider-gun run, where the cost per fly is mostly memory traffic.
- **2.3.1** (December 2026): a full run (`lazy=False`) no longer keeps the bookkeeping only needed for
  retiring cells, so full runs of large rows fit in memory (13,924 cells: 0.9 GB instead of about 18 GB).
  `checks/compare_full_lazy.py` runs a row both ways and compares every cell; `examples/full_vs_lazy` runs it on
  stretches of the glider-gun row.
- **2.3** (December 2026): a faster engine for long runs. `src/world.c` keeps the cave (flies and walls) in C
  between frames, so a run that places and retires cells every few frames no longer copies the whole cave in
  and out each time; `Lattice(..., world=True)` (the default) uses it, and `world=False` gives the original.
  The rules are unchanged: `check_world.py` compares the two engines frame for frame, and
  `check_world_lattice.py` compares whole lattice runs (identical states throughout, e.g. 5,550 cells of the
  glider-gun row with the fuse, compared every 3,000 frames). The glider-gun run with the fuse is about 20
  times faster.
- **2.2** (December 2026): the fuse. `bdturing/fuse.py` and `data/fuse.json` make the input row part of the
  cave: input cells with a comb of wall and (for a 1) a tap spring, lit by a single runner. `run_rule110.py
  --fuse` uses it. The cell, the lattice's other cells and the engine are unchanged.

- **2.1** (December 2026): the glider gun. `examples/glider_gun/` holds an input row with three of Rule 110's
  own gliders, a standard-library script that builds the row and shows the gun forming in Rule 110, and a
  Slurm job for the full cave run. The cell and the engine are unchanged.
- **2.0** (December 2026): a smaller cell. The three input lanes sit 25 squares apart instead of 79, the
  token that carries C's result to the output now takes a short staircase-shaped fiber instead of a long
  glider route, and leftover gliders are caught right where they are made. The cell's parts now fit in
  343 × 83 squares instead of 1,029 × 144, a cell takes 34,944 squares of the plane instead of 144,235,
  and one generation takes 3,047 frames instead of 5,787. The parts are the same kinds and nearly the
  same number (60 flies and 98 wall squares, against 58 and 104).
- **1.0** (December 2026): the first cell.

## Running a cave yourself

`bdsim` runs any cave written as text and prints the result:

```sh
python3 examples/make_examples.py          # writes examples/cell_000.txt .. cell_111.txt
./bdsim 1947 < examples/cell_111.txt > after.txt
```

Each example is the cell at time 0 with the input signals for one case (`cell_LCR.txt`). At frame 1,947
the output signal is on the cell's output path in every case where Rule 110 gives 1. The format:

```
@ X Y        (optional) coordinates of the top-left character
.  empty     #  brick wall
L U R D      firefly facing left / up / right / down
l u r d      butterfly facing left / up / right / down
```

From Python:

```python
from bdturing import load_cell, Lattice
from bdturing.lattice import single_one
cells, sources = single_one(10)            # Rule 110 from a single 1, 10 generations
L = Lattice(cells, sources).run()
print(L.wrong())                           # []
```

## What is here

```
src/flies.c, flies.h     the engine: the fly rules on an unbounded grid (C, no dependencies)
src/bdsim.c              command-line tool: run a text cave for N frames
bdturing/                Python package: engine wrapper and reference rules, gliders, the cell, the lattice
data/cell.json           the cell: springs, walls, input and output signals, lattice vectors
data/gliders.json        the six gliders
data/fuse.json           the fuse: an input cell's comb and track, its tap spring and eaters, the runner
bdturing/fuse.py         the fuse: input cells that set themselves off
checks/                  one script per claim, as above
examples/                the cell as text caves, one per input case; glider_gun/, the glider-gun run
docs/rules.md            the rules, the cell's parts, the lattice and the file formats in detail
```

## Credits

Boulder Dash was created by Peter Liepa with Chris Gray and published by First Star Software in 1984.
The fly rules follow the original engine as documented by the Boulder Dash community, notably the
BDCFF documentation and Peter Broadribb's cave data. The gliders used here match "dancing fly
formations" catalogued on the boulder-dash.nl forum by Arno Weber (from 2019) and by Dustin Bachstein
and others (from 2022); the names in `data/gliders.json` are theirs, tentatively.

The construction search, the simulations and the drafting of the paper were carried out with the help
of Claude (Anthropic), under the authors' direction; the authors checked the results.

## Citing

Please cite the paper:

> S. Hajizadeh and M. S. Lawrence. Boulder Dash is Turing-complete. arXiv:2612.35115 [cs.CC], 2026.
> https://arxiv.org/abs/2612.35115

```bibtex
@misc{hajizadeh2026boulderdash,
  title         = {Boulder Dash is Turing-complete},
  author        = {Hajizadeh, Soroush and Lawrence, Michael S.},
  year          = {2026},
  eprint        = {2612.35115},
  archivePrefix = {arXiv},
  primaryClass  = {cs.CC},
  url           = {https://arxiv.org/abs/2612.35115}
}
```

`CITATION.cff` has the same, for GitHub's "Cite this repository" button.

## License

MIT. See `LICENSE`.

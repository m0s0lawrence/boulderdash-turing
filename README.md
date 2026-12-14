# Boulder Dash is Turing-complete

The cave dynamics of *Boulder Dash* (First Star Software, 1984) are Turing-complete, using only three of
the game's elements: fireflies, butterflies and brick wall. This repository holds the construction and
every check behind it: a Rule 110 cellular automaton built inside a cave, out of small groups of flies
that travel together (gliders), still fly pairs that release gliders when struck (springs), structures
that absorb gliders (eaters), and a lone fly racing along a wall at one square per frame (fiber).

One cell of Rule 110 is 58 flies and 104 wall squares, about 1,030 × 140 squares. Copies of it tile the
plane, and each cell's output becomes an input of three cells in the next generation. Grown from a
single input glider for 100 generations, all 5,350 cells compute exactly what Rule 110 prescribes. Since
Rule 110 is universal (Cook, 2004), so is Boulder Dash on an unbounded cave.

- Paper: *Boulder Dash is Turing-complete*, M. Lawrence (arXiv link to come).
- Video: the 100-generation run, from the single approaching glider to the finished pattern (link to come).

## Quick start

You need a C compiler and Python 3 (standard library only).

```sh
make                                   # builds the engine: ./bdsim and bdturing/libflies.so
cd checks
python3 check_engine.py                # the engine against a literal statement of the rules
python3 check_cell.py                  # the cell, in all 8 input cases
python3 find_neighbours.py             # which cells and signal lanes come near a cell
python3 check_noninterference.py       # the cell with all of them, in all 512 combinations
python3 run_rule110.py                 # 30 generations from a single 1 (1 min)
python3 run_rule110.py 100             # the paper's 100 generations (25 min)
```

Each check prints `RESULT PASS` or `RESULT FAIL`.

## What each check establishes

| Claim in the paper | Command (in `checks/`) | Time* |
| --- | --- | --- |
| The C engine follows the fly rules exactly (300 random crowded caves with walls, 60 frames each); the six gliders have the stated periods and displacements | `check_engine.py` | 5 s |
| **Lemma 1, the cell is correct:** in each of the 8 input cases the output glider is present exactly when Rule 110 gives 1, and nothing is left moving except signals on their lanes | `check_cell.py` | 1 s |
| Only 4 other cells and 2 other signal lanes ever come within 6 squares of a cell's footprint | `find_neighbours.py` | 10 s |
| **Lemma 2, cells do not interfere:** a cell with those 4 neighbours, and the 9 signal lanes that feed them or pass nearby each present or absent: in all 512 combinations every cell computes Rule 110 and nothing stray is left near the cell | `check_noninterference.py` | 1–2 min |
| 100 generations from a single 1: 5,350 cells, all correct | `run_rule110.py 100` | 25 min |
| The lazy simulation (structures placed just in time, debris removed) changes nothing | `run_rule110.py 20 --full` | 3 min |
| Any finite starting row works, not just a single 1 | `run_rule110.py --row 0110100111011 --full` | 10 s |

\*Measured on one core of a cloud machine; `check_noninterference.py` uses all cores (70 s on two). `run_rule110.py` with no argument (30 generations) takes about a minute.

## Running a cave yourself

`bdsim` runs any cave written as text and prints the result:

```sh
python3 examples/make_examples.py          # writes examples/cell_000.txt .. cell_111.txt
./bdsim 4322 < examples/cell_111.txt > after.txt
```

Each example is the cell at time 0 with the input signals for one case (`cell_LCR.txt`). At frame 4,322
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
checks/                  one script per claim, as above
examples/                the cell as text caves, one per input case
docs/rules.md            the rules, the cell's parts, the lattice and the file formats in detail
```

## Credits

Boulder Dash was created by Peter Liepa with Chris Gray and published by First Star Software in 1984.
The fly rules follow the original engine as documented by the Boulder Dash community, notably the
BDCFF documentation and Peter Broadribb's cave data. The gliders used here match "dancing fly
formations" catalogued on the boulder-dash.nl forum by Arno (from 2019) and by Dustin and others (from
2022); the names in `data/gliders.json` are theirs, tentatively.

The construction search, the simulations and the drafting of the paper were carried out with the help
of Claude (Anthropic), under the author's direction; the author checked the results.

## Citing

See `CITATION.cff`. The paper's reference will be added here once it is on arXiv.

## License

MIT. See `LICENSE`.

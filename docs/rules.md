# The rules, the cell and the lattice

## The fly rules

The construction uses only three of Boulder Dash's elements: empty space, brick wall, fireflies and
butterflies. There is no Rockford, no boulder and no amoeba, so nothing ever explodes: flies interact
only by blocking each other.

1. Every fly occupies one square and faces left, up, right or down.
2. Once per frame the engine scans the cave in reading order: rows from top to bottom, each row from
   left to right.
3. When the scan reaches a fly that has not acted yet this frame, the fly acts once.
   - A **firefly** turns left and moves, if the square on its left is empty; otherwise it moves straight
     ahead, if that square is empty; otherwise it turns right and stays where it is.
   - A **butterfly** does the same with left and right exchanged.
4. Walls and other flies block a move. A fly that moves to a square further along the scan (right, or
   down) is marked so that the scan does not move it a second time in the same frame.

These are the rules of the original engine as documented by the Boulder Dash community (see the
references in the paper). `bdturing/engine.py` states them literally in Python (`step`), and
`src/flies.c` implements them fast; `checks/check_engine.py` tests that the two agree frame for frame.
The C engine fixes the scan order at the start of each frame and lets every fly act exactly once, in
that order. That is the same thing: a fly that moved up or left lands on a square the scan has already
passed, and a fly that moved right or down is marked.

The grid is unbounded. Coordinates: x grows to the right, y grows downward; directions are numbered
1 left, 2 up, 3 right, 4 down.

## Gliders

`data/gliders.json` holds the six gliders the construction uses, each as its flies at time 0.

| Glider | Flies | Period | Moves per period | Role | Community name (tentative) |
| --- | --- | --- | --- | --- | --- |
| Y | 4 butterflies | 7 | 1 right, 1 up | signal (a 1) | Crawling-B4 |
| X> | 4 fireflies | 8 | 2 right | token | Fright-4 |
| X< | 4 fireflies | 7 | 1 left, 1 down | deflected token | Crawling-F4 |
| FF | 2 fireflies | 5 | 1 left | helper | FnF |
| FFF | 3 fireflies | 7 | 1 right | helper | Fright-3 |
| BB | 2 butterflies | 5 | 1 up | not used in the final cell | BnB |

## The cell

`data/cell.json` holds one Rule 110 cell:

- `springs`: 28 named groups of flies, 60 flies in all, given at cell time 0. Each is a still oscillator
  (period 2 or 4) until a glider sets it off. `still_period` (840) is a common period of all of them.
- `walls`: 98 wall squares: 66 for the veto fiber and 32 for the staircase fiber on TC's exit.
- `inputs`: the L, C and R signal gliders, each given by its flies at a time `t0`, as they arrive when
  the input is 1.
- `output`: the output signal glider, present when the cell computes 1.
- `output_time`: the latest frame at which an output spring fires (1797). The output is read
  `read_delay` (150) frames later, on the output path: either the glider is there square for square
  (a 1) or the squares are empty (a 0).

The springs, in the order a signal meets them: three chains of three trigger springs (`l_A`..`r_C`) that
turn each passing input into a token; the reflectors (`dA_spr`, `inh_refl`) that return TL after each
test; the fiber flasher and veto springs (`fib_flash`, `fib_C`, `fib_out`); TC's exit, a staircase fiber
with its own flasher and spring (`tc_fib_flash`, `tc_fib_C`), and the two output springs (`tc_out`,
`tr_out`); and the eaters (`eat_*`).

## The lattice

Cell (i, k) is the base cell translated by i·V + k·H, where (frames, dx, dy)

- H = (1403, 186, −161) separates neighbours in one generation, and
- V = (3047, 492, −238) separates successive generations.

Cell (i, k) reads its L, C and R inputs from the outputs of cells (i−1, k−1), (i−1, k) and (i−1, k+1).
So its own output glider passes, in turn, cell (i+1, k−1) as its R input, cell (i+1, k) as its C input
and cell (i+1, k+1) as its L input, whose `eat_in_l` eater then absorbs it.

`bdturing/lattice.py` builds any finite piece of the lattice. In lazy mode (the default) each cell's
springs and walls are placed 1,600 frames before the cell is due (a still oscillator placed at the right
phase is indistinguishable from one that has been there all along) and its still debris is removed 6,500
frames after its output time, only where no other cell owns a square nearby. Both happen far from every
moving glider, so they change only the cost of the simulation; `run_rule110.py --full` runs without
either, for comparison.

## The cave text format

Used by `bdsim` and by `examples/`:

```
@ X Y        (optional) coordinates of the top-left character; default 0 0
.            empty
#            brick wall
L U R D      firefly facing left / up / right / down
l u r d      butterfly facing left / up / right / down
```

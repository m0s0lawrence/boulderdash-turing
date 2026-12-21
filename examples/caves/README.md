# Caves to load in a Boulder Dash engine

BDCFF files (the Boulder Dash Common File Format, as read by GDash and other engines), drawn as maps.
They hold only space, brick wall, steel wall, fireflies and butterflies, plus Rockford's inbox and the exit;
Rockford has nothing to do, and the caves run by themselves at 120 ms a frame.

- `rule110_cell_010.bd`: one Rule 110 cell (`data/cell.json`) with inputs L C R = 0 1 0, so Rule 110 gives 1.
  A single signal glider (four butterflies) climbs an empty lane from the lower left to the cell's C input,
  passes it and flies on up a second lane into an eater; the cell's output glider then leaves up a lane of its
  own into another eater. Each lane rises 80 rows, about half the lattice's cell height. The output leaves the
  cell around frame 2,424; by frame 3,834 everything is still again. 494 x 240 squares.
  `python3 make_cell_010.py` rebuilds it from the cell and checks it by simulating it to the end.
- `rule110_pyramid.bd`: Rule 110 grown from a single 1, out to generation 4: the 22 cells of the single 1's
  light cone (rows 11 / 111 / 1101 / 11111 where they are 1), each a copy of the cell, and one signal glider,
  the single 1's output, about to reach generation 1. Every 1 cell sends its own glider on, through three cells
  of the next generation. The last output is read about 13,900 frames in. 2,789 x 1,682 squares, 1,334 flies.
  `python3 make_pyramid.py` rebuilds it and checks it.
- `rule110_fuse_row.bd`: a self-starting input row. Seven input cells hold 0 1 1 1 0 1 0, joined by one wall
  track; above them are the nine cells that row determines, over three generations (10111 / 110 / 1), two of
  which see 1 1 1 and veto their output. Nothing is injected: the cave starts as the runner, a single firefly at
  the foot of the first input cell's track, is released. It runs the whole row like a fuse, reaching each input
  cell exactly when it must fire. About 16,800 frames to the end. 2,758 x 1,988 squares.
  `python3 make_fuse_row.py` rebuilds it and checks it.

Each script takes the lattice (in full mode: every structure present from the start) at the moment of its one
outside event, the seed glider or the runner's release, writes the cave as it is at that moment, and checks
that the lattice run from there gives every cell its Rule 110 value with no collision (`bdcff.py`).
At 120 ms a frame, the two large caves take about half an hour of game time; most engines can run faster.

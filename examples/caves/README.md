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

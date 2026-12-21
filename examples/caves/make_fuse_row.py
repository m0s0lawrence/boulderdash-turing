"""rule110_fuse_row.bd: a self-starting input row lit by a single firefly, as one BDCFF cave
(python3 make_fuse_row.py rewrites it).

The input row 0 1 1 1 0 1 0 is a row of seven input cells (bdturing/fuse.py), and above it the triangle of
cells that row determines: three generations, nine cells, including two cells that see 1 1 1 and must veto
their output. Nothing is injected: the cave starts at the moment the runner, a firefly at the foot of the first
input cell's track, is released. It runs along the whole row, and each 1 cell's tap launches its signal
glider exactly on time. Built with the Lattice in full mode and checked: from this moment the lattice gives
every cell its Rule 110 value, with no collision, and the runner is swallowed at the end of the row."""
import os
from bdcff import snapshot, run_to_end, write
from bdturing.lattice import from_row
from bdturing.fuse import Fuse

ROW = [0, 1, 1, 1, 0, 1, 0]
cells, src = from_row(ROW)
T0, state, walls, L = snapshot(cells, src, fuse=Fuse())
runner = [g for (t, kind, g) in L.events if kind == 1][0].at(T0)
T = max(L.end_time(), L.t_end) + 600
seen, end = run_to_end(state, walls, T0, T)
n = len(L.state); gens = max(i for i, k in L.cells)
pic = " / ".join("".join(str(L.val[(i, k)]) for k in sorted(kk for (ii, kk) in L.cells if ii == i)) for i in range(1, gens + 1))
desc = (f"A Rule 110 input row that sets itself off, built from fireflies, butterflies and brick wall (boulderdash-turing). "
        f"The bottom row is seven input cells holding {' '.join(map(str, ROW))}, joined by one long wall track; above them are "
        f"the {n} cells that row determines, over {gens} generations ({pic}). The cave starts as a single firefly, the runner, "
        f"is released at the foot of the first input cell's track: it runs along the whole row like a burning fuse, "
        f"reaching each input cell exactly when it must fire, and every 1 cell launches its signal glider. "
        f"The last output is read around frame {L.end_time() - 400 - T0}. Nothing here is for Rockford to do; the cave runs by itself.")
W, H, rk, off = write(os.path.join(os.path.dirname(os.path.abspath(__file__)), "rule110_fuse_row.bd"),
                      "Rule 110 in Boulder Dash: a self-starting input row", "Rule 110 input row 0111010, lit by a fuse",
                      desc, state, walls, seen, min(runner))
print("written rule110_fuse_row.bd", W, "x", H, "flies", len(state), "walls", len(walls), "cells", n,
      "frames", T - T0, "rows", pic, "Rockford at", rk)

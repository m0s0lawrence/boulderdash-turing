"""rule110_pyramid.bd: Rule 110 grown from a single 1 for four generations, as one BDCFF cave
(python3 make_pyramid.py rewrites it).

The cave holds every cell of the light cone of the single 1 out to generation 4 (22 cells), with all their
springs, eaters and walls, and one signal glider: the output of the single 1, about to reach its first three
cells. Everything after that is the cave's own physics. Built with the Lattice in full mode and checked: the
lattice run from this moment gives every cell its Rule 110 value, with no collision."""
import os
from bdcff import snapshot, run_to_end, write
from bdturing.lattice import single_one, rule110_rows

GENS = 4
cells, src = single_one(GENS)
T0, state, walls, L = snapshot(cells, src)
seed = [g for (t, kind, g) in L.events if kind == 1][0].at(T0)
T = L.end_time() + 600
seen, end = run_to_end(state, walls, T0, T)
ones = sum(L.state.values()); n = len(L.state)
rows = rule110_rows({k: b for (i, k), b in src.items()}, GENS)
pic = " / ".join("".join(str(L.val.get((i, k), 0)) for k in sorted(kk for (ii, kk) in L.cells if ii == i)).strip("0") for i in range(1, GENS + 1))
desc = (f"Rule 110 grown from a single 1, out to generation {GENS}, built from fireflies, butterflies and brick wall "
        f"(boulderdash-turing). The cave holds the {n} cells of the single 1's light cone, each a copy of the same cell, "
        f"and one signal glider (four butterflies): the single 1's output, about to reach the first generation. "
        f"Each cell that computes a 1 sends its own signal glider on up and to the right, through three cells of the next generation. "
        f"The rows, generation by generation (left to right along the lattice): {pic}. "
        f"The last output is read around frame {T - 600 - T0}. Nothing here is for Rockford to do; the cave runs by itself.")
W, H, rk, off = write(os.path.join(os.path.dirname(os.path.abspath(__file__)), "rule110_pyramid.bd"),
                      "Rule 110 in Boulder Dash: a small pyramid", "Rule 110 from a single 1, 4 generations",
                      desc, state, walls, seen, min(seed))
print("written rule110_pyramid.bd", W, "x", H, "flies", len(state), "walls", len(walls), "cells", n, "ones", ones,
      "frames", T - T0, "rows", pic, "Rockford at", rk)

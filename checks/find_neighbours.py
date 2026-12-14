"""Check 3a: which other cells, and which signal lanes, ever come near a cell?

Flies interact only with adjacent squares.  The footprint of a cell is every square its flies and walls
occupy, plus every square any of its gliders occupies in any of the 8 input cases, apart from the signal
gliders on its input and output lanes (lanes are treated separately, below).  We list:
  - the cells whose footprint comes within MARGIN squares of the footprint of cell (0, 0);
  - the source cells whose output glider, on its way from its source to the eater of the last cell that
    reads it, comes within MARGIN squares of the footprint of cell (0, 0), other than cell (0, 0)'s own inputs.
The result is written to checks/neighbours.json and used by check_noninterference.py."""
import itertools, json, os
from _common import ROOT, simulate
from bdturing import load_cell
from bdturing.lattice import add

MARGIN = 6
c = load_cell(); TE = c.TE
def D(i, k): return add(add((0, 0, 0), c.V, i), c.H, k)

foot = set(c.structures()) | set(c.walls)
for case in itertools.product((0, 1), repeat=3):
    st = c.structures(); lanes = [c.inputs[nm] for nm, b in zip("LCR", case) if b] + [c.output]
    for g in lanes[:-1]: st.update(g.at(0))
    cur = dict(st)
    for t in range(1, TE + 2500):
        cur = simulate(cur, 1, c.walls)
        on_lane = set()
        for g in lanes: on_lane |= set(g.at(t))
        foot |= {p for p in cur if p not in on_lane}
print("footprint of one cell: %d squares" % len(foot))
dil = {(x + a, y + b) for (x, y) in foot for a in range(-MARGIN, MARGIN + 1) for b in range(-MARGIN, MARGIN + 1)}

near = []
for di in range(-3, 4):
    for dk in range(-12, 13):
        if (di, dk) == (0, 0): continue
        d = D(di, dk)
        if any((x + d[1], y + d[2]) in dil for (x, y) in foot): near.append((di, dk))
print("cells whose footprint comes within %d squares: %s" % (MARGIN, near))

E = c.springs[c.spare_eater]; ec = (sum(p[0] for p in E) / len(E), sum(p[1] for p in E) / len(E))
own = {(-1, -1), (-1, 0), (-1, 1), (0, 0)}
lanes = []
for di in range(-5, 3):
    for dk in range(-24, 24):
        if (di, dk) in own: continue
        g = c.output.translate(D(di, dk)); DL = D(di + 1, dk + 1); ex, ey = ec[0] + DL[1], ec[1] + DL[2]
        t0 = D(di, dk)[0] + TE - 60
        for t in range(t0, t0 + 9000, 2):
            st = g.at(t); cx, cy = g.center(t)
            if abs(cx - ex) < 5 and abs(cy - ey) < 5: break          # eaten by the last cell that reads it
            if any(p in dil for p in st): lanes.append((di, dk)); break
print("other signal lanes that pass within %d squares: from cells %s" % (MARGIN, lanes))
json.dump(dict(margin=MARGIN, footprint_squares=len(foot), near_cells=near, near_lanes=lanes, footprint=sorted(foot)),
          open(os.path.join(ROOT, "checks", "neighbours.json"), "w"), indent=1)

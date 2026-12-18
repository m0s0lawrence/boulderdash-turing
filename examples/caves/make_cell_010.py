"""rule110_cell_010.bd: a BDCFF cave of one Rule 110 cell computing 0 1 0 -> 1 (python3 make_cell_010.py rewrites it).

One input glider (to the cell's C input) flies in along an empty lane, passes the cell and flies on along a lane
to an eater; the cell's output glider leaves along a lane of its own to a second eater.  Each lane is LANE squares
(diagonally: the glider rises LANE rows), about half the lattice's 161-row cell height.  Built from data/cell.json
by the Lattice (full mode), and checked by simulating the cave to the end."""
import sys, os, json
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", ".."))
from bdturing import Lattice
from bdturing.engine import simulate
LANE = 80

cells, src = {(1, 0)}, {(0, -1): 0, (0, 0): 1, (0, 1): 0}
def lattice(shift_in=0, shift_out=0):
    L = Lattice(cells, src, lazy=False, world=False)
    L.spare = {k: (d[0] - 7 * shift_out, d[1] - shift_out, d[2] + shift_out) for k, d in L.spare.items()}
    d = L.D((1, 1)); in_eater = (d[0] - 7 * shift_in, d[1] - shift_in, d[2] + shift_in)   # stands in for (1, 1)'s L input
    return L, in_eater

def run(T0, shift_in, shift_out, frames):
    """the cave at T0 and its run: states every frame (dicts), the walls"""
    L, ie = lattice(shift_in, shift_out)
    L.events = sorted([((T0 if e[1] in (0, 1) else e[0]), e[1], e[2]) for e in L.events], key=lambda e: (e[0], e[1]))
    L.t = T0; L.ei = 0
    while L.ei < len(L.events) and L.events[L.ei][0] <= L.t: L._event()
    for p, v in L.c.placed(ie, T0, [L.c.spare_eater]).items():
        assert p not in L.cur and p not in L.walls; L.cur[p] = v
    return L

c = Lattice(cells, src, lazy=False, world=False).c
Dc = Lattice(cells, src).D((1, 0)); Ds = Lattice(cells, src).D((0, 0))
gin = c.output.translate(Ds); gout = c.output.translate(Dc)
tread = Dc[0] + c.TE + c.read_delay

# 1. where the cell's structures are (walls, springs): the glider is "at the cell" when within 3 squares of them
L0, _ = lattice()
struct = set(c.placed_walls(Dc)) | set(c.placed(Dc, 0))
near = {(x + a, y + b) for (x, y) in struct for a in range(-3, 4) for b in range(-3, 4)}
def touching(g, t): return any(p in near for p in g.at(t))
tin = [t for t in range(Dc[0] - 4000, Dc[0] + 6000) if touching(gin, t)]
tin0, tin1 = min(tin), max(tin)            # the input glider's first and last contact with the cell
tout1 = max(t for t in range(tread - 3000, tread + 3000) if touching(gout, t))
print("input touches the cell at", tin0, "..", tin1, "; output last touches it at", tout1, "(read at", tread, ")")
T0 = tin0 - 7 * LANE                      # the input starts LANE squares out

# 2. where each glider is eaten with the eaters as the Lattice puts them, then bring them nearer
def caught(L, g, t_from):
    """first time after t_from that glider g is no longer in straight flight"""
    cur = dict(L.cur); t = L.t; walls = L.walls
    while True:
        cur = simulate(cur, 1, walls); t += 1
        if t >= t_from and (t - t_from) % 7 == 0 and g.present(cur, t) != 1: return t
L = run(T0, 0, 0, 0)
cin = caught(L, gin, tin1 + 7); cout = caught(L, gout, tout1 + 7)
sh_in = (cin - tin1) // 7 - LANE; sh_out = (cout - tout1) // 7 - LANE
print("eaten at", cin, cout, "-> bring the eaters", sh_in, "and", sh_out, "periods nearer")

# 3. the cave, and its check
L = run(T0, sh_in, sh_out, 0)
state, walls = dict(L.cur), set(L.walls)
seen = set(state); cur = dict(state); t = T0; T = L.end_time() + 7 * LANE + 600
while t < T:
    cur = simulate(cur, 1, walls); t += 1; seen |= set(cur)
L.run()
assert not L.wrong() and not L.collisions and L.state[(1, 0)] == 1, (L.state, L.collisions)
print("Rule 110 checks: cell gives", L.state[(1, 0)], "; flies at the end", len(cur), "at the start", len(state))
d = {"T0": T0, "state": [[x, y, k, dd] for (x, y), (k, dd) in state.items()], "walls": sorted(walls),
     "seen": sorted(seen), "start": sorted(gin.at(T0)), "read": tread, "end": T}


# --- the BDCFF file: a steel border round the cave; Rockford's inbox (and the exit 3 squares on) where no fly ever comes, as near the input's start as that allows
BD = {('F', 1): 'Q', ('F', 2): 'o', ('F', 3): 'O', ('F', 4): 'q', ('B', 1): 'C', ('B', 2): 'b', ('B', 3): 'B', ('B', 4): 'c'}
seen = {tuple(p) for p in d["seen"]}; walls = {tuple(p) for p in d["walls"]}
pts = seen | walls
m = 6
x0 = min(p[0] for p in pts) - m; x1 = max(p[0] for p in pts) + m; y0 = min(p[1] for p in pts) - m; y1 = max(p[1] for p in pts) + m
bad = {(x + a, y + b) for (x, y) in pts for a in range(-5, 6) for b in range(-5, 6)}
tx, ty = min(tuple(p) for p in d["start"])
best = None
for y in range(y0 + 2, y1 - 1):
    for x in range(x0 + 2, x1 - 4):
        if all((x + k, y) not in bad for k in range(4)):
            dist = abs(x - tx) + abs(y - ty)
            if best is None or dist < best[0]: best = (dist, x, y)
_, rx, ry = best
W = x1 - x0 + 3; H = y1 - y0 + 3; ox = 1 - x0; oy = 1 - y0
g = [[' '] * W for _ in range(H)]
for x in range(W): g[0][x] = g[H - 1][x] = 'W'
for y in range(H): g[y][0] = g[y][W - 1] = 'W'
for (x, y) in walls: g[y + oy][x + ox] = 'w'
for x, y, k, dr in d["state"]: g[y + oy][x + ox] = BD[(k, dr)]
g[ry + oy][rx + ox] = 'P'; g[ry + oy][rx + 3 + ox] = 'X'
frames = d["end"] - d["T0"]; read = d["read"] - d["T0"]
txt = f"""[BDCFF]
Version=0.5
[game]
Name=Rule 110 in Boulder Dash: one cell
Author=Soroush Hajizadeh and Michael S. Lawrence
Date=2026-12
Description=One cell of the Rule 110 lattice built from fireflies, butterflies and brick wall (boulderdash-turing, data/cell.json). Its inputs are L C R = 0 1 0, so Rule 110 gives 1. A single signal glider (four butterflies) climbs an empty lane from the lower left to the cell's C input, passes it and flies on up a second lane into an eater; the cell then sends its output glider up a third lane into another eater. The output leaves the cell around frame {read}, and by frame {frames} everything is still again. Nothing here is for Rockford to do: he starts beside the input lane, and the cave runs by itself.
Levels=1

[cave]
Name=Rule 110 cell, 0 1 0
Size={W} {H}
DiamondsRequired=0
CaveTime=999
CaveScheduling=ms
FrameTime=120
Colors=Black Black Orange Red White White White
[map]
""" + "\n".join("".join(r) for r in g) + """
[/map]
[/cave]
"""
out = os.path.join(HERE, "rule110_cell_010.bd"); open(out, "w").write(txt)
print("written", out, W, "x", H, "Rockford at", rx + ox, ry + oy, "frames", frames, "read at", read)

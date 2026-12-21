"""Shared by the example-cave scripts: snapshot a full-mode Lattice at the moment it starts running by itself,
check it, and write it as a BDCFF cave (steel border; Rockford's inbox and the exit where no fly ever comes)."""
import sys, os
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", ".."))
from bdturing import Lattice
from bdturing.engine import simulate

BD = {('F', 1): 'Q', ('F', 2): 'o', ('F', 3): 'O', ('F', 4): 'q', ('B', 1): 'C', ('B', 2): 'b', ('B', 3): 'B', ('B', 4): 'c'}

def snapshot(cells, sources, fuse=None):
    """the cave at the moment of its one outside event (the seed glider, or the runner's release), from which on
    everything is the cave's own physics; and the check that the lattice computes Rule 110 from there"""
    L = Lattice(cells, sources, lazy=False, world=False, fuse=fuse)
    T0 = min(e[0] for e in L.events if e[1] == 1)
    assert sum(1 for e in L.events if e[1] == 1) == 1, "one outside event only"
    L.advance(T0)
    state, walls = dict(L.cur), set(L.walls)
    L.run()
    assert not L.wrong() and not L.collisions, (L.wrong(), L.collisions)
    return T0, state, walls, L

def run_to_end(state, walls, T0, T):
    """simulate the cave itself to T: every square a fly ever visits, and the flies at the end"""
    seen = set(state); cur = dict(state)
    for _ in range(T - T0):
        cur = simulate(cur, 1, walls); seen |= set(cur)
    return seen, cur

def write(path, name, cave_name, description, state, walls, seen, near):
    pts = set(seen) | set(walls)
    m = 6
    x0 = min(p[0] for p in pts) - m; x1 = max(p[0] for p in pts) + m
    y0 = min(p[1] for p in pts) - m; y1 = max(p[1] for p in pts) + m
    bad = {(x + a, y + b) for (x, y) in pts for a in range(-5, 6) for b in range(-5, 6)}
    tx, ty = near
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
    for (x, y), (k, dr) in state.items(): g[y + oy][x + ox] = BD[(k, dr)]
    g[ry + oy][rx + ox] = 'P'; g[ry + oy][rx + 3 + ox] = 'X'
    txt = f"""[BDCFF]
Version=0.5
[game]
Name={name}
Author=Soroush Hajizadeh and Michael S. Lawrence
Date=2026-12
Description={description}
Levels=1

[cave]
Name={cave_name}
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
    open(path, "w").write(txt)
    return W, H, (rx + ox, ry + oy), (ox, oy)

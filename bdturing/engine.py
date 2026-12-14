"""The fly rules.  `simulate` runs the C engine (src/flies.c, built by `make`); `step` is a plain-Python
reference implementation of one frame, used to test the C engine.

A cave state is a dict {(x, y): (kind, direction)}: kind 'F' (firefly) or 'B' (butterfly), direction
1 left, 2 up, 3 right, 4 down; x grows to the right and y downward.  Walls are a set of (x, y)."""
import ctypes, os, sys

LEFT, UP, RIGHT, DOWN = 1, 2, 3, 4
STEP = {LEFT: (-1, 0), UP: (0, -1), RIGHT: (1, 0), DOWN: (0, 1)}
TURN_LEFT = {UP: LEFT, RIGHT: UP, DOWN: RIGHT, LEFT: DOWN}
TURN_RIGHT = {UP: RIGHT, RIGHT: DOWN, DOWN: LEFT, LEFT: UP}

def step(state, walls=frozenset()):
    """One frame, in plain Python, following the rules literally: scan the squares in reading order; a fly
    that has not acted this frame acts once; a fly that moves right or down is marked so the scan does not
    move it again."""
    cells = dict(state)
    acted = set()
    for p in sorted(state, key=lambda q: (q[1], q[0])):
        if p in acted or p not in cells:
            continue
        kind, d = cells[p]
        pref, other = (TURN_LEFT, TURN_RIGHT) if kind == 'F' else (TURN_RIGHT, TURN_LEFT)
        for nd in (pref[d], d):
            q = (p[0] + STEP[nd][0], p[1] + STEP[nd][1])
            if q not in cells and q not in walls:
                del cells[p]
                cells[q] = (kind, nd)
                acted.add(q)
                break
        else:
            cells[p] = (kind, other[d])
            acted.add(p)
    return cells

_here = os.path.dirname(os.path.abspath(__file__))
_lib = None
for name in ("libflies.so", "libflies.dylib"):
    path = os.path.join(_here, name)
    if os.path.exists(path):
        _lib = ctypes.CDLL(path)
        _lib.bd_simulate.argtypes = [ctypes.c_int, ctypes.POINTER(ctypes.c_int), ctypes.c_int, ctypes.POINTER(ctypes.c_int), ctypes.c_int]
        _lib.bd_simulate.restype = ctypes.c_int
        break

def simulate(state, frames, walls=()):
    """Run `frames` frames and return the new state.  Uses the C engine if it has been built."""
    if frames <= 0:
        return dict(state)
    if _lib is None:
        print("bdturing: C engine not built (run `make`); using the slow Python engine", file=sys.stderr)
        w = set(walls)
        for _ in range(frames):
            state = step(state, w)
        return state
    items = list(state.items())
    flat = []
    for (x, y), (k, d) in items:
        flat += [x, y, 0 if k == 'F' else 1, d]
    arr = (ctypes.c_int * max(4, len(flat)))(*flat)
    wl = [c for p in walls for c in p]
    warr = (ctypes.c_int * max(2, len(wl)))(*wl)
    err = _lib.bd_simulate(len(items), arr, len(wl) // 2, warr, frames)
    if err:
        raise ValueError("bd_simulate failed (%d): two things on one square?" % err)
    return {(arr[4 * i], arr[4 * i + 1]): ('F' if arr[4 * i + 2] == 0 else 'B', arr[4 * i + 3]) for i in range(len(items))}

def shift(state, dx, dy):
    return {(x + dx, y + dy): v for (x, y), v in state.items()}

def clusters(state, reach=3):
    """Group flies that are within `reach` squares of each other (Chebyshev distance), via union-find."""
    ps = list(state); idx = {p: i for i, p in enumerate(ps)}; par = list(range(len(ps)))
    def find(i):
        while par[i] != i:
            par[i] = par[par[i]]; i = par[i]
        return i
    for i, (x, y) in enumerate(ps):
        for a in range(-reach, reach + 1):
            for b in range(-reach, reach + 1):
                j = idx.get((x + a, y + b))
                if j is not None:
                    ri, rj = find(i), find(j)
                    if ri != rj: par[ri] = rj
    groups = {}
    for i, p in enumerate(ps):
        groups.setdefault(find(i), {})[p] = state[p]
    return list(groups.values())

def read_cave(text):
    """Parse the text cave format of `bdsim` (see src/bdsim.c).  Returns (state, walls)."""
    state, walls = {}, set(); x0 = y0 = 0; row = 0
    for line in text.splitlines():
        if line.startswith('@'):
            x0, y0 = map(int, line[1:].split()); continue
        for col, ch in enumerate(line):
            x, y = x0 + col, y0 + row
            if ch == '#': walls.add((x, y))
            elif ch.upper() in "LURD" and ch.strip():
                state[(x, y)] = ('F' if ch.isupper() else 'B', "LURD".index(ch.upper()) + 1)
        row += 1
    return state, walls

def write_cave(state, walls=()):
    pts = list(state) + list(walls)
    if not pts: return "@ 0 0\n"
    mnx = min(p[0] for p in pts); mny = min(p[1] for p in pts); mxx = max(p[0] for p in pts); mxy = max(p[1] for p in pts)
    g = [['.'] * (mxx - mnx + 1) for _ in range(mxy - mny + 1)]
    for (x, y) in walls: g[y - mny][x - mnx] = '#'
    for (x, y), (k, d) in state.items():
        ch = "?LURD"[d]; g[y - mny][x - mnx] = ch if k == 'F' else ch.lower()
    return "@ %d %d\n" % (mnx, mny) + "\n".join("".join(r) for r in g) + "\n"

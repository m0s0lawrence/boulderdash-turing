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

# --- a persistent cave (src/world.c), for long runs -------------------------------------------------------
_P = ctypes.c_void_p; _I = ctypes.c_int; _IP = ctypes.POINTER(ctypes.c_int)
if _lib is not None and hasattr(_lib, "w_new"):
    for _n, _r, _a in (("w_new", _P, []), ("w_free", None, [_P]), ("w_count", _I, [_P]), ("w_get", _I, [_P, _I, _I]),
                       ("w_add_fly", _I, [_P, _I, _I, _I, _I]), ("w_remove_fly", _I, [_P, _I, _I]),
                       ("w_add_walls", _I, [_P, _I, _IP]), ("w_remove_walls", None, [_P, _I, _IP]),
                       ("w_region", _I, [_P, _I, _I, _I, _I, _IP]), ("w_region_count", _I, [_P, _I, _I, _I, _I]),
                       ("w_region_walls", _I, [_P, _I, _I, _I, _I, _IP]), ("w_step", _I, [_P, _I]), ("w_dump", _I, [_P, _IP]), ("w_compact", None, [_P])):
        getattr(_lib, _n).restype = _r; getattr(_lib, _n).argtypes = _a

class World:
    """The cave's flies and walls, kept in C between frames (src/world.c).  Reads and writes like the dict of
    flies {(x, y): (kind, direction)} that `simulate` takes, plus wall and region operations, so a Lattice can
    use it in place of that dict.  Same rules as `simulate`, frame for frame (checks/check_world.py)."""
    def __init__(self):
        if _lib is None or not hasattr(_lib, "w_new"): raise RuntimeError("the C engine is not built (run `make`)")
        self.h = _lib.w_new()
    def __del__(self):
        try: _lib.w_free(self.h)
        except Exception: pass
    def __len__(self): return _lib.w_count(self.h)
    @staticmethod
    def _dec(c): c -= 1; return ('F' if c // 5 == 0 else 'B', c % 5)
    def get(self, p, default=None):
        c = _lib.w_get(self.h, p[0], p[1])
        return self._dec(c) if c > 0 else default
    def __contains__(self, p): return _lib.w_get(self.h, p[0], p[1]) > 0
    def __getitem__(self, p):
        v = self.get(p)
        if v is None: raise KeyError(p)
        return v
    def __setitem__(self, p, v):
        if _lib.w_add_fly(self.h, p[0], p[1], 0 if v[0] == 'F' else 1, v[1]) < 0:
            raise ValueError("a fly placed on a wall at %s" % (p,))
    def __delitem__(self, p):
        if not _lib.w_remove_fly(self.h, p[0], p[1]): raise KeyError(p)
    def update(self, d):
        for p, v in d.items(): self[p] = v
    @staticmethod
    def _unpack(arr, m): return {(arr[4 * i], arr[4 * i + 1]): ('F' if arr[4 * i + 2] == 0 else 'B', arr[4 * i + 3]) for i in range(m)}
    def as_dict(self):
        n = len(self); arr = (ctypes.c_int * max(4, 4 * n))(); m = _lib.w_dump(self.h, arr); return self._unpack(arr, m)
    def items(self): return self.as_dict().items()
    def __iter__(self): return iter(self.as_dict())
    def region(self, x0, y0, x1, y1):
        """the flies in the box x0..x1, y0..y1"""
        n = _lib.w_region_count(self.h, x0, y0, x1, y1); arr = (ctypes.c_int * max(4, 4 * n))()
        m = _lib.w_region(self.h, x0, y0, x1, y1, arr); return self._unpack(arr, m)
    def add_walls(self, w):
        flat = [c for p in w for c in p]; arr = (ctypes.c_int * max(2, len(flat)))(*flat)
        if _lib.w_add_walls(self.h, len(flat) // 2, arr): raise ValueError("a wall placed on a fly")
    def remove_walls(self, w):
        flat = [c for p in w for c in p]; arr = (ctypes.c_int * max(2, len(flat)))(*flat)
        _lib.w_remove_walls(self.h, len(flat) // 2, arr)
    def walls_in(self, x0, y0, x1, y1):
        arr = (ctypes.c_int * max(2, 2 * (x1 - x0 + 1) * (y1 - y0 + 1)))()
        m = _lib.w_region_walls(self.h, x0, y0, x1, y1, arr); return {(arr[2 * i], arr[2 * i + 1]) for i in range(m)}
    def step(self, frames):
        if frames > 0: _lib.w_step(self.h, frames)
    def compact(self): _lib.w_compact(self.h)      # free storage for parts of the cave left empty

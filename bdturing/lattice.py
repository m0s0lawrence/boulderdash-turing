"""A lattice of copies of the cell computing Rule 110.

Cell (i, k) -- generation i, position k -- is the base cell translated in space and time by
D(i, k) = i*V + k*H.  It reads its L, C, R inputs from the outputs of cells (i-1, k-1), (i-1, k), (i-1, k+1).
A 1 is a signal glider on the cell's output path at the prescribed time; a 0 is no glider.

Cells outside the computation are left out.  Cells of generation 0 (or any other cell whose output is
given rather than computed) are `sources`: if their value is 1, their output glider is injected, as if
a cell had produced it.  A cell whose output has no successor in the lattice to eat it after its last use
gets that successor's eater (`spare_eater`), so stray signals do not fly off forever.

With `fuse=Fuse()` (bdturing.fuse), generation 0 is a row of input cells that set themselves off, and nothing is
injected: one runner, released at the foot of the first input cell, reaches each input cell exactly when it must
fire (see fuse.py).

Lazy mode (the default) places each cell's springs and walls `act` frames before the cell is due and,
`ret` frames after its output time, removes the still debris that only that cell owns.  Both happen far
from any moving glider, so they change only the cost of the simulation, not its outcome; the checks run
both ways on smaller lattices to confirm it."""
import time
from .engine import simulate, clusters, World
from .cell import load_cell
from .engine import shift

def _shiftw(w, dx, dy): return {(x + dx, y + dy) for x, y in w}

def rule110(l, c, r): return int((c or r) and not (l and c and r))

def add(a, b, k=1): return tuple(x + k * y for x, y in zip(a, b))

def rule110_rows(row, gens):
    """Rule 110 by hand: list of rows (dicts k -> bit), starting from `row`."""
    rows = [dict(row)]
    for _ in range(gens):
        prev = rows[-1]; ks = range(min(prev) - 1, max(prev) + 2)
        rows.append({k: rule110(prev.get(k - 1, 0), prev.get(k, 0), prev.get(k + 1, 0)) for k in ks})
    return rows

def single_one(gens):
    """Cells and sources for Rule 110 grown from a single 1, out to `gens` generations: the light cone only."""
    C_ = gens + 3
    sources = {(0, k): (1 if k == C_ else 0) for k in range(0, C_ + 4)}
    cells = [(i, k) for i in range(1, gens + 1) for k in range(C_ - i - 1, C_ + 2)]
    return cells, sources

def from_row(bits):
    """Cells and sources for a finite initial row of bits: the triangle it determines."""
    sources = {(0, k): b for k, b in enumerate(bits)}
    R_ = (len(bits) - 1) // 2
    cells = [(i, k) for i in range(1, R_ + 1) for k in range(i, len(bits) - i)]
    return cells, sources

class Lattice:
    def __init__(self, cells, sources, cell=None, lazy=True, act=1600, ret=6500, approach=0, fuse=None, world=True):
        self.c = c = cell or load_cell()
        self.world = world        # keep the cave in C between frames (World): same rules, far less copying
        self.fuse = fuse
        self.inputs = sorted(k for k in sources if k[0] == 0) if fuse else []
        self.cells = sorted(cells, key=lambda k: self.D(k)[0])
        have = set(self.cells)
        # values: the rule, applied to the sources
        self.val = dict(sources)
        for k in self.cells:
            i, kk = k
            # an input that is neither a cell nor a source is 0: such a cell is outside the light cone of
            # every 1, so it would never receive a glider or produce one
            self.val[k] = rule110(*[self.val.get((i - 1, kk + d), 0) for d in (-1, 0, 1)])
        # inputs that come from outside: the sources' outputs that some cell reads
        needed = {(i - 1, kk + d) for (i, kk) in self.cells for d in (-1, 0, 1)} - have
        extra_src = set(sources) - have
        self.injections = []
        for k in sorted(needed | extra_src):
            if fuse and k[0] == 0: continue                          # with the fuse, the input cells make their own signals
            if sources.get(k, 0):
                D = self.D(k)
                self.injections.append((c.TE + c.inject_delay + D[0] - approach, c.output.translate(D)))
        self.spare = {k: self.D((k[0] + 1, k[1] + 1)) for k in self.cells if (k[0] + 1, k[1] + 1) not in have}
        self.lazy = lazy; self.act = act; self.ret = ret
        ev = []
        for k in self.cells:
            D = self.D(k)
            ev.append((D[0] - act if lazy else None, 0, k))
            if lazy: ev.append((D[0] + c.TE + ret, 2, k))
            ev.append((D[0] + c.TE + c.read_delay, 3, k))
        for t_, g in self.injections: ev.append((t_, 1, g))
        if fuse and self.inputs:
            for k in self.inputs:
                D = self.D(k)
                ev.append((D[0] + fuse.runner_time - 300 if lazy else None, 4, k))
                if lazy: ev.append((D[0] + c.TE + ret, 2, k))
            D0 = self.D(self.inputs[0]); (p, v), = fuse.runner_start.items()
            runner = {(p[0] + D0[1], p[1] + D0[2]): v}
            ev.append((D0[0] + fuse.runner_time, 1, type("Runner", (), {"at": staticmethod(lambda t, r=runner: dict(r))})()))
            DL = self.D(self.inputs[-1])
            self.t_end = fuse.runner_arrival(DL, _shiftw(fuse.walls(last=True), DL[1], DL[2]))
        t0 = min(e[0] for e in ev if e[0] is not None) - 1
        ev = [((t0 if e[0] is None else e[0]), e[1], e[2]) for e in ev]
        ev.sort(key=lambda e: (e[0], e[1]))
        self.events = ev; self.ei = 0; self.t = t0
        self.cur = World() if world else {}; self.walls = set()
        self.placed = {}; self.owner = {}; self.state = {}; self.done = set(); self.active = set(); self.retired = set()
        self.collisions = []
    def D(self, k): return add(add((0, 0, 0), self.c.V, k[0]), self.c.H, k[1])
    def end_time(self): return max(self.D(k)[0] for k in self.cells) + self.c.TE + 400
    def _place(self, k):
        c = self.c; D = self.D(k)
        pos = dict(c.placed(D, self.t))
        if k in self.spare: pos.update(c.placed(self.spare[k], self.t, [c.spare_eater]))
        w = c.placed_walls(D)
        for p, v in pos.items():
            if p in self.cur or p in self.walls: self.collisions.append(("place", k, p))
            self.cur[p] = v
        for p in w:
            if p in self.cur or p in self.walls: self.collisions.append(("wall", k, p))
        self.walls |= w
        if self.world: self.cur.add_walls(w)
        if self.lazy:                    # (the zone is only for retiring the cell, which a full run never does)
            zone = {(x + a, y + b) for (x, y) in list(pos) + list(w) for a in range(-3, 4) for b in range(-3, 4)}
            for p in zone: self.owner.setdefault(p, set()).add(k)
        else: zone = None
        self.placed[k] = (set(pos), w, zone); self.active.add(k)
    def _place_input(self, k):
        f = self.fuse; D = self.D(k); last = k == self.inputs[-1]
        w = _shiftw(f.walls(last=last), D[1], D[2])
        pos = f.flies(self.c, D, self.t, self.val.get(k, 0), self.walls | w, last=last, t_end=getattr(self, "t_end", None))
        for p, v in pos.items():
            if p in self.cur or p in self.walls or p in w: self.collisions.append(("place", k, p))
            self.cur[p] = v
        for p in w:
            if p in self.cur or p in self.walls: self.collisions.append(("wall", k, p))
        self.walls |= w
        if self.world: self.cur.add_walls(w)
        if self.lazy:                    # (the zone is only for retiring the cell, which a full run never does)
            zone = {(x + a, y + b) for (x, y) in list(pos) + list(w) for a in range(-3, 4) for b in range(-3, 4)}
            for p in zone: self.owner.setdefault(p, set()).add(k)
        else: zone = None
        self.placed[k] = (set(pos), w, zone); self.active.add(k)
    def _retire(self, k):
        pos, w, zone = self.placed.pop(k)
        if self.world:
            # only flies near the zone can matter: read just its box from the cave (and in 8 frames a fly
            # meets only walls within 9 squares of where it starts)
            x0 = min(p[0] for p in zone); x1 = max(p[0] for p in zone); y0 = min(p[1] for p in zone); y1 = max(p[1] for p in zone)
            box = self.cur.region(x0 - 4, y0 - 4, x1 + 4, y1 + 4)
            cand = {p: v for p, v in box.items() if p in zone}
        else:
            box = self.cur
            cand = {p: v for p, v in self.cur.items() if p in zone}
        if cand:
            local = {p: v for p, v in box.items() if any((p[0] + a, p[1] + b) in zone for a in (-4, 0, 4) for b in (-4, 0, 4))}
            later = simulate(local, 8, self.cur.walls_in(x0 - 16, y0 - 16, x1 + 16, y1 + 16) if self.world else self.walls)
            for cl in clusters(cand, 3):
                # only still debris owned by this cell alone; never a glider passing by
                if all(later.get(p) == v for p, v in cl.items()) and all(self.owner.get(p) == {k} for p in cl):
                    for p in cl: del self.cur[p]
        for p in zone:
            o = self.owner.get(p)
            if o is not None:
                o.discard(k)
                if not o: del self.owner[p]
        self.walls -= w
        if self.world: self.cur.remove_walls(w); self.cur.compact() if len(self.retired) % 64 == 63 else None
        self.active.discard(k); self.retired.add(k)
    def advance(self, to):
        while self.t < to:
            nxt = min(self.events[self.ei][0] if self.ei < len(self.events) else to, to)
            if nxt > self.t:
                if self.world: self.cur.step(nxt - self.t)
                else: self.cur = simulate(self.cur, nxt - self.t, self.walls)
                self.t = nxt
            while self.ei < len(self.events) and self.events[self.ei][0] <= self.t:
                _, kind, obj = self.events[self.ei]; self.ei += 1
                if kind == 0: self._place(obj)
                elif kind == 4: self._place_input(obj)
                elif kind == 1:
                    g = obj.at(self.t)
                    if any(p in self.cur or p in self.walls for p in g): self.collisions.append(("inject", self.t))
                    self.cur.update(g)
                elif kind == 2: self._retire(obj)
                else:
                    self.state[obj] = self.c.output.translate(self.D(obj)).present(self.cur, self.t); self.done.add(obj)
    def run(self, report=None, every=30):
        T = self.end_time(); t0 = time.time(); last = t0
        while self.t < T:
            self.advance(min(T, self.t + 2000))
            if report and time.time() - last > every:
                last = time.time(); report(self, time.time() - t0)
        return self
    def wrong(self): return [k for k in self.state if self.state[k] != self.val[k]]

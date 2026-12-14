"""The Rule 110 cell, read from data/cell.json."""
import json, os
from .engine import simulate, shift
from .glider import Glider

DATA = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "data", "cell.json")

def _state(lst): return {(x, y): (k, d) for x, y, k, d in lst}

class Cell:
    def __init__(self, path=DATA):
        d = json.load(open(path))
        self.raw = d
        self.springs = {name: _state(v) for name, v in d["springs"].items()}
        self.walls = {tuple(p) for p in d["walls"]}
        s = d["signal"]
        mk = lambda g: Glider(_state(g["flies"]), g["t0"], s["period"], s["displacement"])
        self.inputs = {k: mk(v) for k, v in d["inputs"].items()}
        self.output = mk(d["output"])
        self.TE = d["output_time"]; self.read_delay = d["read_delay"]; self.inject_delay = d["inject_delay"]
        self.still_period = d["still_period"]
        self.H = tuple(d["lattice"]["H"]); self.V = tuple(d["lattice"]["V"])
        self.spare_eater = d["spare_eater"]
        self._phase_cache = {}
    def nflies(self): return sum(len(v) for v in self.springs.values())
    def structures(self, names=None):
        """All spring flies at cell time 0."""
        out = {}
        for name, S in self.springs.items():
            if names is None or name in names: out.update(S)
        return out
    def springs_at(self, t, names=None):
        """Spring flies at cell time t.  Springs are still oscillators, so only t mod still_period matters;
        they are simulated without walls, as they never touch one while still."""
        ph = t % self.still_period; key = (ph, tuple(sorted(names)) if names else None)
        if key not in self._phase_cache:
            base = self.structures(names)
            # walk to the phase from the nearest cached phase
            self._phase_cache[key] = simulate(base, ph)
        return self._phase_cache[key]
    def placed(self, D, t, names=None):
        """Spring flies of the cell translated by D = (frames, dx, dy), as they are at global time t."""
        dt, dx, dy = D
        return shift(self.springs_at(t - dt, names), dx, dy)
    def placed_walls(self, D):
        return {(x + D[1], y + D[2]) for (x, y) in self.walls}

_cell = None
def load_cell(path=DATA):
    global _cell
    if _cell is None or path != DATA: _cell = Cell(path)
    return _cell

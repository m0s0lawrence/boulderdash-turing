"""The fuse: an input row that sets itself off.

An ordinary run injects each input 1's output glider at the moment a cell would have produced it. With the
fuse, nothing is injected: the input row is a row of *input cells*, set up once, and a single firefly (the
runner) is released at the foot of the first one. That lights the fuse; everything after it is the cave's
own physics.

Every input cell has the same track (data/fuse.json): a vertical wall (the spine), a comb of short
horizontal walls (fingers) sticking east from it, and at the top a horizontal wall (the ceiling) that runs
east to the foot of the next input cell's spine. The runner, a firefly, keeps the wall on its left: it climbs
the spine, runs along each finger and back, and climbs on along the ceiling into the next cell. Its path
through one cell is exactly 1,403 frames long, the lattice's time step from one cell of a row to the next,
so it reaches every input cell exactly when that cell must fire.

A 1 cell also holds a tap spring on its comb's top finger. When the runner brushes it, the tap launches a
signal glider onto the cell's R input path, frame-exact; the glider sets off the cell's own R trigger
springs (r_A, r_B, r_C, with their helper eater eat_2_FF), which build a token, and is then eaten (r_eater).
The token travels to the cell's output spring (tr_out) and the output signal leaves exactly as an ordinary
cell's would. A 0 cell holds only the track. At the end of the row, the last ceiling is short, and a firefly
spinning at its tip swallows the runner.

Each input cell sits inside the space of the cell it replaces and of the generation -1 cell above-left of it
(which does not exist: an input row has no previous row). Lattice(..., fuse=Fuse()) uses it."""
import json, os
from .engine import simulate, shift

DATA = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "data", "fuse.json")

def _state(lst): return {(x, y): (k, d) for x, y, k, d in lst}

class Fuse:
    def __init__(self, path=DATA):
        d = json.load(open(path))
        self.d = d
        self.cycle = d["cycle"]
        self.tap_time = d["tap_time"]; self.tap_spring = _state(d["tap_spring"])
        self.springs = d["springs"]; self.r_eater = _state(d["r_eater"])
        x, y, k, dr = d["runner_start"]; self.runner_start = {(x, y): (k, dr)}; self.runner_time = d["runner_time"]
        self.end_eater = _state(d["end_eater"])
    def walls(self, last=False):
        """an input cell's track, in its own frame; the last cell of a row has a short ceiling"""
        d = self.d; xs, yc, yj = d["spine_x"], d["ceiling_y"], d["jog_y"]
        w = {(xs, y) for y in range(yj, yc + 161)}                     # the spine (its foot is the previous ceiling's end)
        w |= {(xs + 1, y) for y in range(yc, yj)}                      # above the jog, one column east
        n = d["end_ceiling_length"] if last else d["ceiling_length"]
        w |= {(x, yc) for x in range(xs + 1, xs + n + 1)}              # the ceiling
        fy = d["tap_finger_y"]; comb = d["comb"]
        rows = [(fy + 3 * (len(comb) - j), e) for j, e in enumerate(comb)] + [(fy, d["tap_finger_end"])]
        for y, e in rows: w |= {(x, y) for x in range(xs + 1, e + 1)}
        return w
    def end_tip(self):
        """where the last ceiling ends (cell frame), and the runner's approach to it"""
        d = self.d; tip = (d["spine_x"] + d["end_ceiling_length"], d["ceiling_y"])
        return tip, (tip[0] - d["end_approach"], tip[1] + 1)
    def flies(self, cell, D, t, bit, walls, last=False, t_end=None):
        """the flies of input cell at offset D = (t0, x, y), at time t (walls: the cave's walls around it)"""
        pos = {}
        if bit:
            pos.update(cell.placed(D, t, self.springs))
            pos.update(shift(simulate(self.r_eater, (t - D[0]) % cell.still_period), D[1], D[2]))
            pos.update(simulate(shift(self.tap_spring, D[1], D[2]), (t - (self.tap_time + D[0])) % 4, walls))
        if last:
            tip, _ = self.end_tip()
            pos.update(simulate(shift(self.end_eater, tip[0] + D[1], tip[1] + D[2]), (t - t_end) % 4, walls))
        return pos
    def runner_arrival(self, D, last_walls):
        """when the runner reaches the end eater's approach, in the row's last cell (at offset D)"""
        _, ap = self.end_tip()
        (p, v), = self.runner_start.items()
        st = {(p[0] + D[1], p[1] + D[2]): v}; t = D[0] + self.runner_time
        goal = (ap[0] + D[1], ap[1] + D[2])
        for _ in range(3 * self.cycle):
            st = simulate(st, 1, last_walls); t += 1
            (q, w), = st.items()
            if q == goal and w[1] == 3: return t
        raise RuntimeError("the runner never reaches the end of the row")

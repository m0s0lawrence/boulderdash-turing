"""A glider: a group of flies that repeats its shape every `period` frames, displaced by `displacement`."""
from .engine import simulate, shift

class Glider:
    def __init__(self, flies, t0, period=7, displacement=(1, -1)):
        self.flies = dict(flies); self.t0 = t0; self.period = period; self.disp = tuple(displacement)
        self._phases = [self.flies]
        for _ in range(period - 1):
            self._phases.append(simulate(self._phases[-1], 1))
        back = simulate(self._phases[-1], 1)
        if back != shift(self.flies, *self.disp):
            raise ValueError("not a glider with period %d and displacement %s" % (period, self.disp))
    def at(self, t):
        """The glider's flies at time t (it is defined for all t, as if it had always been flying)."""
        q, m = divmod(t - self.t0, self.period)
        return shift(self._phases[m], q * self.disp[0], q * self.disp[1])
    def translate(self, D):
        """The same glider moved by the space-time vector D = (frames, dx, dy)."""
        dt, dx, dy = D
        g = Glider.__new__(Glider)
        g.flies = shift(self.flies, dx, dy); g.t0 = self.t0 + dt; g.period = self.period; g.disp = self.disp
        g._phases = [shift(p, dx, dy) for p in self._phases]
        return g
    def present(self, state, t):
        """1 if the glider is in `state` at time t square for square, 0 if all its squares are empty, -1 otherwise."""
        g = self.at(t)
        if all(state.get(p) == v for p, v in g.items()): return 1
        if not any(p in state for p in g): return 0
        return -1
    def center(self, t):
        g = self.at(t); return (sum(p[0] for p in g) / len(g), sum(p[1] for p in g) / len(g))

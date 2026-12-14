import os, sys
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, ROOT)
from bdturing.engine import simulate, clusters

def normal(state):
    mx = min(x for x, y in state); my = min(y for x, y in state)
    return tuple(sorted(((x - mx, y - my), v) for (x, y), v in state.items()))

def signal_shapes(cell):
    g = cell.output
    return {normal(g.at(g.t0 + i)) for i in range(g.period)}

def movers(state, walls, frames=8):
    """Clusters of flies that are not still (still structures have periods dividing 8)."""
    later = simulate(state, frames, walls)
    return [cl for cl in clusters(state, 3) if not all(later.get(p) == v for p, v in cl.items())]

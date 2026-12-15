"""Boulder Dash is Turing-complete: Rule 110 built from fireflies, butterflies and brick wall."""
from .engine import simulate, step, LEFT, UP, RIGHT, DOWN
from .glider import Glider
from .cell import Cell, load_cell
from .lattice import Lattice, rule110, rule110_rows
from .fuse import Fuse

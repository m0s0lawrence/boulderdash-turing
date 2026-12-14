"""Write the cell as text caves that `bdsim` (or any Boulder Dash engine) can run: one per input case,
with the springs, walls and the input signal gliders as they are at cell time 0.

    python3 examples/make_examples.py
    ./bdsim 4322 < examples/cell_111.txt     # the cell after its output time; compare with cell_011.txt"""
import itertools, os, sys
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, os.path.dirname(HERE))
from bdturing import load_cell
from bdturing.engine import write_cave
c = load_cell()
for case in itertools.product((0, 1), repeat=3):
    st = c.structures()
    for nm, b in zip("LCR", case):
        if b: st.update(c.inputs[nm].at(0))
    name = os.path.join(HERE, "cell_%d%d%d.txt" % case)
    open(name, "w").write(write_cave(st, c.walls))
print("wrote 8 caves, %d x %d squares" % (max(p[0] for p in c.walls | set(c.structures())) - min(p[0] for p in c.walls | set(c.structures())) + 1,
                                          max(p[1] for p in c.walls | set(c.structures())) - min(p[1] for p in c.walls | set(c.structures())) + 1))

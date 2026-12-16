"""Check: the lazy simulation (each cell's structures placed just before it computes, still debris of finished
cells cleared) gives exactly the same cave computation as a full one (every structure present from the first
frame, nothing ever removed): every cell's value, read from the flies, compared one by one.

    python3 compare_full_lazy.py --row 0110100111... [--fuse]"""
import sys, time, resource
from _common import ROOT
from bdturing import Lattice, Fuse
from bdturing.lattice import from_row
a = sys.argv
bits = [int(c) for c in a[a.index("--row") + 1]]
fuse = "--fuse" in a
cells, sources = from_row(bits)
res = {}
for mode in ("lazy", "full"):
    t0 = time.time()
    L = Lattice(cells, sources, lazy=(mode == "lazy"), fuse=Fuse() if fuse else None)
    L.run(report=lambda z, s, m=mode: print("  %s: frame %d, %d cells read, %d wrong, %d flies, %d s" % (m, z.t, len(z.state), len(z.wrong()), len(z.cur), s), flush=True), every=600)
    res[mode] = (dict(L.state), list(L.collisions))
    print("%s run: %d cells read, %d disagreeing with Rule 110, %d collisions, %.0f s, max memory %.1f GB" %
          (mode, len(L.state), len(L.wrong()), len(L.collisions), time.time() - t0, resource.getrusage(resource.RUSAGE_SELF).ru_maxrss / 1048576), flush=True)
    del L
(sl, cl), (sf, cf) = res["lazy"], res["full"]
same = sl == sf and len(sl) == len(cells)
print("row of %d, %d cells%s: lazy and full %s, cell for cell" % (len(bits), len(cells), " (fuse)" if fuse else "", "IDENTICAL" if same else "DIFFERENT"))
print("RESULT", "PASS" if same and not cl and not cf else "FAIL")

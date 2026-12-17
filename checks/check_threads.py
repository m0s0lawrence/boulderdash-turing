"""Check: the threaded engine (src/world_mt.c) runs Rule 110 rows exactly as the single-thread one (src/world.c).

For each row, lazy and full, with and without the fuse, it runs the Lattice with threads=0 (world.c) and with
1, 2, 3 and 4 threads, and compares every cell read, every collision and the final cave, fly for fly.  It then
stops a threaded full run partway, saves it, and carries on from the checkpoint with another number of threads.

    python3 check_threads.py [--quick]
"""
import sys, os, time, tempfile
from _common import ROOT
from bdturing import Lattice, Fuse
from bdturing.lattice import from_row

quick = "--quick" in sys.argv
rows = ["101", "1101", "0110111"] if quick else ["101", "1101", "0110111", "1001101110", "11111000100110"]
ok = True

def run(bits, lazy, fuse, threads, stop=None, resume=None):
    cells, sources = from_row([int(c) for c in bits])
    L = Lattice(cells, sources, lazy=lazy, fuse=Fuse() if fuse else None, threads=threads)
    if resume: L.resume(resume)
    if stop is None: L.run()
    else: L.advance(stop)
    return L

for bits in rows:
    for lazy in (True, False):
        for fuse in (False, True):
            t0 = time.time()
            ref = run(bits, lazy, fuse, 0); rc = ref.cur.as_dict()
            res = []
            for th in (1, 2, 3, 4):
                L = run(bits, lazy, fuse, th)
                same = L.state == ref.state and L.collisions == ref.collisions and L.cur.as_dict() == rc and L.t == ref.t
                res.append("%d:%s" % (th, "same" if same else "DIFFERENT")); ok &= same
            print("row %-15s %-4s %-8s %5d cells, %d wrong: %s  (%.0f s)" % (bits, "lazy" if lazy else "full", "fuse" if fuse else "injected",
                  len(ref.cells), len(ref.wrong()), " ".join(res), time.time() - t0), flush=True)
            ok &= not ref.wrong()
            if not lazy:
                # save partway with 3 threads, carry on with 2 (and with 1)
                d = tempfile.mkdtemp(); ck = os.path.join(d, "ck.pkl")
                T = ref.end_time(); mid = ref.events[0][0] + (T - ref.events[0][0]) // 2
                A = run(bits, lazy, fuse, 3, stop=mid); A.save(ck)
                for th in (2, 1):
                    B = run(bits, lazy, fuse, th, resume=ck)
                    same = B.state == ref.state and B.collisions == ref.collisions and B.cur.as_dict() == rc
                    print("    checkpoint at frame %d (3 threads), carried on with %d: %s" % (mid, th, "same" if same else "DIFFERENT"), flush=True)
                    ok &= same
print("RESULT", "PASS" if ok else "FAIL")

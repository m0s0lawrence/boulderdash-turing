"""Check 2 (Lemma 1, the cell is correct): run one cell, alone, in each of the 8 input cases.
The output glider must be on the output path at the read time exactly when Rule 110 gives 1, the square
for square glider or nothing at all; and once the cell has finished, nothing may be left moving except
signal gliders on the C and R input lanes and the output lane."""
import itertools
from _common import simulate, signal_shapes, movers, normal
from bdturing import load_cell, rule110

c = load_cell(); sig = signal_shapes(c); allok = True
print("cell: %d flies in %d springs, %d wall squares; output read at frame %d" % (c.nflies(), len(c.springs), len(c.walls), c.TE + c.read_delay))
for case in itertools.product((0, 1), repeat=3):
    st = c.structures(); lanes = []
    for nm, b in zip("LCR", case):
        if b: st.update(c.inputs[nm].at(0)); lanes.append(c.inputs[nm])
    t_read = c.TE + c.read_delay
    cur = simulate(st, t_read, c.walls)
    got = c.output.present(cur, t_read); want = rule110(*case)
    t_end = c.TE + 2500
    cur = simulate(cur, t_end - t_read, c.walls)
    stray = []
    allowed = [g for g in lanes if g is not c.inputs["L"]] + ([c.output] if want else [])
    for cl in movers(cur, c.walls):
        if normal(cl) in sig and any(all(cur.get(p) == v for p, v in g.at(t_end).items()) and set(g.at(t_end)) == set(cl) for g in allowed): continue
        stray.append(sorted(cl)[0])
    ok = got == want and not stray
    allok &= ok
    print("L C R = %d %d %d: Rule 110 gives %d, the cave gives %s; stray movers: %d  %s" % (case + (want, {1: "1", 0: "0", -1: "garbled"}[got], len(stray), "ok" if ok else "FAILED")))
print("RESULT", "PASS" if allok else "FAIL")

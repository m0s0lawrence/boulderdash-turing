"""The glider-gun input row, and what Rule 110 does with it (standard library only).

The row is ether, then three Rule 110 gliders from Martinez, McIntosh, Seck Tuoh Mora and Chapa Vergara
(J. Cellular Automata 3:231-270, 2008; arXiv:0706.3348) that collide and build a glider gun:
D1(C,f3_1), C1(A,f1_1) and Ebar(B,f1_1). We space them 4 and 5 ether copies apart (the paper uses 1 and 1);
of all spacings from 1 to 6 copies, only these two build the gun.

usage:
  python3 rule110_gun.py                  # write gun_row.txt, run Rule 110 on it, report the gun
  python3 rule110_gun.py --ppm            # ... and draw it (gun.ppm: black 1, white 0, gliders orange)
  python3 rule110_gun.py --spacing 1 1    # the paper's original spacing
"""
import sys

ET = "11111000100110"                                   # the ether: reproduces itself every 7 generations
D1, C1, EB = "1111100010011011111100110", "111110000", "111110111111011111010"
args = sys.argv[1:]
n1, n2 = (int(args[args.index("--spacing") + 1]), int(args[args.index("--spacing") + 2])) if "--spacing" in args else (4, 5)
ROW = ET * 41 + D1 + ET * n1 + C1 + ET * n2 + EB + ET * 46
X0 = 14 * 41                                            # where D1 starts

def run(row_str, gens):
    rows = [[int(c) for c in row_str]]
    for i in range(1, gens + 1):
        prev = rows[-1]
        rows.append([None if (x < i or x >= len(prev) - i) else
                     int((prev[x] or prev[x + 1]) and not (prev[x - 1] and prev[x] and prev[x + 1])) for x in range(len(prev))])
    return rows

def gun(rows):
    """first generation from which a 50-cell window repeats every 77 generations, 20 cells further left"""
    for g in range(160, len(rows) - 160):
        for x in range(X0 - 100, X0 + 300, 2):
            w = range(x, x + 50)
            try:
                if all(rows[g + 77][c - 20] == rows[g][c] for c in w) and all(rows[g + 154][c - 40] == rows[g][c] for c in w):
                    if sum(rows[g][c] != rows[g - 7][c] for c in w) >= 15: return g, x - X0
            except TypeError:
                pass
    return None

if __name__ == "__main__":
    if (n1, n2) == (4, 5): open("gun_row.txt", "w").write(ROW + "\n")
    G = (len(ROW) - 1) // 2
    print("row: %d cells (D1 at %d, then %d ether copies, C1, %d copies, Ebar); triangle: %d generations, %d cells"
          % (len(ROW), X0, n1, n2, G, G * G))
    rows = run(ROW, 560)
    r = gun(rows)
    print("glider gun:", "complete by generation %d, %d cells from D1's start" % r if r else "none")
    if "--ppm" not in args: sys.exit(0)
    # a picture: black 1, white 0, gliders (cells that differ from 7 generations earlier) orange
    a0, a1 = X0 - 70, X0 + 300
    with open("gun.ppm", "w") as f:
        f.write("P3 %d %d 255\n" % (a1 - a0, len(rows)))
        for i, row in enumerate(rows):
            px = []
            for c in range(a0, a1):
                v = row[c]
                if v is None: px.append("47 48 56")
                elif i >= 7 and rows[i - 7][c] is not None and v != rows[i - 7][c]: px.append("205 75 10" if v else "255 175 120")
                else: px.append("20 20 22" if v else "236 236 240")
            f.write(" ".join(px) + "\n")
    print("wrote gun.ppm")

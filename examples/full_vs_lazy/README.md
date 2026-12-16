# Full vs lazy on large rows

`run_full_vs_lazy.slurm` runs `checks/compare_full_lazy.py` on four stretches of the glider-gun input row
(`rows.txt`), with the fuse: each row once lazily (structures placed just before a cell computes, still debris of
finished cells cleared, as in every long run) and once in full (every structure present from the first frame,
nothing removed), and compares the value of every cell read from the cave. Each ends `RESULT PASS` when the two
runs agree cell for cell, every cell agrees with Rule 110, and there are no collisions.

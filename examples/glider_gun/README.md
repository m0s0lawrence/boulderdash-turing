# The glider gun

Rule 110 computes with its own gliders, traveling through the periodic background (the *ether*,
`11111000100110` repeated) and colliding. This run shows that machinery working inside the cave.

`gun_row.txt` is the input row, 1,399 cells: 41 copies of the ether, then three gliders from Martínez,
McIntosh, Seck Tuoh Mora and Chapa Vergara (J. Cellular Automata 3:231–270, 2008; arXiv:0706.3348),
D1(C,f3_1), C1(A,f1_1) and Ē(B,f1_1), separated by 4 and 5 ether copies, then 46 more ether copies.
In Rule 110, D1 drifts right, C1 stays put and Ē moves left; they collide at about generation 290, and by
generation 307 the debris has become a glider gun that repeats every 77 generations (shifted 20 cells
left) and fires gliders both ways, its first three shots to the right at about generations 345, 422 and 499.

The paper spaces the gliders one ether copy apart. Spacing matters, because a collision depends on the
gliders' relative phases: of the spacings 1 to 6 on each side, only (1, 1) and (4, 5) build the gun.
We use (4, 5) so that the approach is easy to watch.

```sh
python3 rule110_gun.py                 # rebuilds gun_row.txt and reports the gun, in Rule 110 itself (seconds)
python3 rule110_gun.py --spacing 1 1   # the paper's spacing
python3 rule110_gun.py --ppm           # also draws it: gun.ppm, gliders in orange
cd ../../checks
python3 run_rule110.py --row "$(cat ../examples/glider_gun/gun_row.txt)"     # the cave: 488,601 cells, 3.5-4 days
```

With `--fuse` the input row is made of input cells that set themselves off (`bdturing/fuse.py`): one runner,
released at the foot of the first input cell, lights the fuse, and nothing is injected:

```sh
python3 run_rule110.py --row "$(cat ../examples/glider_gun/gun_row.txt)" --fuse   # about 4 days
python3 run_rule110.py --row "$(python3 -c "ET='11111000100110'; print(ET*2 + '1111100010011011111100110' + ET*4 + '111110000' + ET*5 + '111110111111011111010' + ET*2)")" --fuse   # a 237-cell stretch with all three gliders, 75 min
```

The cave run computes every cell the row determines (generation i holds positions i to 1,398 − i, a
triangle of 699 generations), exactly as the infinite row padded with ether would give. `run_gun.slurm`
runs it as a Slurm job.

In full mode (every cell placed at the first frame, nothing ever removed) the gun row has about 29 million
flies; `run_gun_full.slurm` runs it with as many threads as the job has CPUs, saving a checkpoint every hour
(see the comments in the script for changing the core count or continuing a stopped job).

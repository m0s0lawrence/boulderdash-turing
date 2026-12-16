#!/bin/bash
#SBATCH --job-name=bd_full_lazy
#SBATCH --partition=long
#SBATCH --time=7-00:00:00
#SBATCH --cpus-per-task=1
#SBATCH --mem=8G
#SBATCH --array=0-3
#SBATCH --output=bd_full_lazy_%A_%a.log
# Lazy vs full simulation of stretches of the glider-gun input row, lit by the fuse: each array task runs one
# row both ways and compares every cell's value read from the cave.  Rows (rows.txt): the first 76 and 150
# cells of the gun row, the 237-cell stretch holding all three gliders, and the first 300 cells
# (1,406 / 5,550 / 13,924 / 22,350 cells).  Full runs take roughly 1 h / 6 h / 1-2 days / 2-3 days.
set -e
cd "${REPO:-$SLURM_SUBMIT_DIR/boulderdash-turing}"
make
ROW=$(sed -n "$((SLURM_ARRAY_TASK_ID + 1))p" examples/full_vs_lazy/rows.txt)
cd checks && python3 compare_full_lazy.py --row "$ROW" --fuse

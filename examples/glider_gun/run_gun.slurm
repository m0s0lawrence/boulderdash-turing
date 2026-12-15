#!/bin/bash
#SBATCH --job-name=bd_gun
#SBATCH --time=7-00:00:00
#SBATCH --cpus-per-task=1
#SBATCH --mem=8G
#SBATCH --output=bd_gun_%j.log
# The full Boulder Dash simulation of the glider-gun run: every one of the 488,601 cells the input row determines
# is computed by fireflies and butterflies and checked against Rule 110. Expect 3.5-4 days on one core.
# Submit from the repository root:  sbatch examples/glider_gun/run_gun.slurm
# With the fuse (the input row sets itself off, nothing injected):  sbatch --export=ALL,FUSE=1 examples/glider_gun/run_gun.slurm
set -e
make
cd checks
python3 run_rule110.py --row "$(cat ../examples/glider_gun/gun_row.txt)" ${FUSE:+--fuse}

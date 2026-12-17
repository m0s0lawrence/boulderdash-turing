#!/bin/bash
#SBATCH --job-name=bd_gun_full
#SBATCH --partition=long
#SBATCH --time=7-00:00:00
#SBATCH --cpus-per-task=64
#SBATCH --mem=128G
#SBATCH --output=bd_gun_full_%j.log
# The glider-gun row in full mode: every one of the 488,601 cells is placed at the first frame and nothing is
# ever removed; the input row is lit by the fuse.  The cave is stepped by as many threads as the job has CPUs
# (src/world_mt.c: same results as one thread, checks/check_threads.py).
#
# The run saves itself to gun_full.ckpt every hour and, if that file exists when it starts, carries on from it,
# with whatever number of CPUs the new job has.  So the core count can be changed at submission, e.g.
#   sbatch examples/glider_gun/run_gun_full.slurm                                 # 64 cores, long partition
#   sbatch --cpus-per-task=32 examples/glider_gun/run_gun_full.slurm              # if 64 cores won't start
#   sbatch -p normal --time=1-00:00:00 --cpus-per-task=96 examples/glider_gun/run_gun_full.slurm
# and a job that is stopped (time limit, preemption, scancel) is continued by submitting it again.
# Submit from the repository root.  Keep the checkpoint where the next job can see it (here: the repository).
set -e
make -B           # build here, for this machine
CPUS=${SLURM_CPUS_PER_TASK:-1}
export OMP_NUM_THREADS=1
echo "node $(hostname), $CPUS threads, $(date)"
cd checks
python3 -u run_rule110.py --row "$(cat ../examples/glider_gun/gun_row.txt)" --fuse --full \
    --threads "$CPUS" --checkpoint ../gun_full.ckpt --checkpoint-every ${CKPT_EVERY:-3600}

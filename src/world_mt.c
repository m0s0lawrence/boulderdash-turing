/* world_mt.c -- the persistent cave of world.c, stepped by several threads at once, with exactly the same result.
 *
 * Why it is exact.  In a frame the flies act one at a time in reading order (top row first, each row left to
 * right).  A fly reads and writes only its own row and the rows just above and below it, so the actions of two
 * flies more than two rows apart touch no square in common, and they can run in either order, or at the same
 * time, with the same result.  The cave is cut into horizontal bands, one per thread, each at least two rows of
 * blocks (8 rows) tall, and the threads run as a staggered wave:
 *   - a band starts a frame only when the band above has finished that frame (so the rows just above it are as
 *     the reading order says they should be when its top rows act);
 *   - a band starts the last row of blocks of a frame only when the band below has finished the first row of
 *     blocks of the previous frame (so the rows just below it are too).
 * Every pair of actions whose rows are within two of each other then happens in reading order, and that is all
 * the sequential order is needed for.  checks/check_world_mt.py compares the result with world.c frame for frame.
 *
 * Storage: blocks of 16 x 4 squares as in world.c, found through a two-level directory (a hash of 64 x 64-block
 * pages, then the page) that several threads can read and add to at once.
 * Copyright (c) 2026 Soroush Hajizadeh and Michael S. Lawrence.  MIT license. */
#define _GNU_SOURCE
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <pthread.h>
#include <stdatomic.h>
#include <sched.h>
#include <time.h>

static const int SX[5] = {0, -1, 0, 1, 0}, SY[5] = {0, 0, -1, 0, 1};
static const int LEFTOF[5] = {0, 4, 1, 2, 3};
static const int RIGHTOF[5] = {0, 2, 3, 4, 1};

#define BXS 4
#define BYS 2
#define BW (1 << BXS)
#define BH (1 << BYS)
#define OFS (1 << 28)
typedef uint16_t mask;
typedef struct block {
    int bx, by;
    _Atomic int nfly, nused, inA;     /* shared by the rows of the block, which neighbouring bands may change at once */
    mask fm[BH];                      /* flies in each row */
    mask mv[BH]; int mvf[BH];         /* flies that moved here this frame (valid when mvf == the frame) */
    signed char v[BW * BH];           /* 0 empty, -2 wall, 1 + 5*kind + direction a fly */
} block;

#define PGS 6                         /* pages of 64 x 64 blocks */
#define PG (1 << PGS)
typedef struct { _Atomic(block *) s[PG * PG]; } page;
#define TOPBITS 21                    /* page directory: up to 2M pages (fixed size: no rehash while threads run) */
#define TOPN ((size_t)1 << TOPBITS)

/* a read of the cave at the end of frame t: which of its squares hold which flies (see wm_probe) */
typedef struct probe { int t, n, id, res, y0, y1; int *xy, *code; } probe;

typedef struct band {
    int lo, hi;                       /* block rows lo .. hi-1 (the first band starts at -inf, the last ends at +inf) */
    block **A; int na, cap;           /* its blocks holding flies, in reading order */
    block **Q; int nq, qcap; pthread_mutex_t qm;   /* blocks that gained flies, to be merged in */
    _Atomic int top_done, all_done;   /* last frame whose first block row / whole band is finished */
    probe **ph, **pe; int nph, npe, cph, cpe;  /* its reads in this step: before top_done / at the end of the frame */
    double t_work, t_up, t_down, t_set; long nfl;   /* timing (BD_STATS): working, waiting above / below, settling */
} band;

typedef struct world {
    _Atomic int64_t *tk; _Atomic(page *) *tp;
    block **A; int na, acap;          /* outside stepping: all blocks holding flies, in reading order */
    block **Q; int nq, qcap;
    int nflies, frame;
    int nth; band *B; pthread_t *th; int nf;                    /* threads, and the frames to run */
    pthread_mutex_t gm; pthread_cond_t gc, dc; int gen, ndone, quit;
    int tnow;                                                   /* the caller's clock (wm_set_time), for reads */
    probe *P; int np, pcap, pnext, psorted, pdone;              /* reads, by time; P[pdone..pnext) wait to be collected */
    pthread_mutex_t pm; int64_t *pkey; page **plist; int npl, cpl;   /* every page, to visit them without the hash */
    double *cost;                                               /* seconds per fly in each band, from the last step */
    int rehome, nbar, gbar;                                     /* move blocks to the memory of their band's thread */
} world;

typedef struct { world *W; int64_t ck; page *cp; int band; } ctx;   /* per thread: last page looked up */

/* ---------- directory ---------- */
static inline uint64_t mixh(int64_t k) { return (uint64_t)k * 0x9E3779B97F4A7C15ULL; }
static page *pfind(ctx *C, int px, int py, int make) {
    int64_t key = (((int64_t)px << 32) | (uint32_t)py) + 1;             /* never 0 */
    if (key == C->ck && C->cp) return C->cp;
    world *W = C->W; size_t h = (size_t)(mixh(key) >> (64 - TOPBITS));
    for (;;) {
        int64_t k = atomic_load_explicit(&W->tk[h], memory_order_acquire);
        if (k == key) {
            page *P;
            while (!(P = atomic_load_explicit(&W->tp[h], memory_order_acquire))) sched_yield();
            C->ck = key; C->cp = P; return P;
        }
        if (k == 0) {
            if (!make) return NULL;
            int64_t z = 0;
            if (atomic_compare_exchange_strong(&W->tk[h], &z, key)) {
                page *P = calloc(1, sizeof(page)); atomic_store_explicit(&W->tp[h], P, memory_order_release);
                pthread_mutex_lock(&W->pm);
                if (W->npl == W->cpl) { W->cpl = W->cpl ? 2 * W->cpl : 1024; W->plist = realloc(W->plist, W->cpl * sizeof(page *)); W->pkey = realloc(W->pkey, W->cpl * sizeof(int64_t)); }
                W->plist[W->npl] = P; W->pkey[W->npl++] = key;
                pthread_mutex_unlock(&W->pm);
                C->ck = key; C->cp = P; return P;
            }
            continue;                                                    /* someone else took the slot: look again */
        }
        h = (h + 1) & (TOPN - 1);
    }
}
static inline block *bget(ctx *C, int bx, int by) {
    page *P = pfind(C, bx >> PGS, by >> PGS, 0);
    return P ? atomic_load_explicit(&P->s[((by & (PG - 1)) << PGS) | (bx & (PG - 1))], memory_order_acquire) : NULL;
}
static block *bmake(ctx *C, int bx, int by) {
    page *P = pfind(C, bx >> PGS, by >> PGS, 1);
    _Atomic(block *) *s = &P->s[((by & (PG - 1)) << PGS) | (bx & (PG - 1))];
    block *B = atomic_load_explicit(s, memory_order_acquire);
    if (B) return B;
    block *N = calloc(1, sizeof(block)); N->bx = bx; N->by = by;
    if (atomic_compare_exchange_strong(s, &B, N)) return N;
    free(N); return B;
}
static int blkbefore(const block *a, const block *b) { return a->by < b->by || (a->by == b->by && a->bx < b->bx); }
static int blkcmp(const void *a, const void *b) { const block *p = *(block *const *)a, *q = *(block *const *)b; return blkbefore(p, q) ? -1 : blkbefore(q, p) ? 1 : 0; }

/* merge the queued blocks into a sorted list.  `drop`: also drop blocks left without flies -- only when no other
 * thread is running (while the bands run, a neighbouring band may be putting a fly into one of them) */
static void merge(block ***Ap, int *na, int *cap, block **Q, int nq, int drop) {
    block **A = *Ap; int m = 0, q = 0;
    if (drop) {
        for (int i = 0; i < *na; i++) { block *B = A[i]; if (B->nfly) A[m++] = B; else B->inA = 0; }
        *na = m;
        for (int i = 0; i < nq; i++) { block *B = Q[i]; if (B->nfly) Q[q++] = B; else B->inA = 0; }
    } else q = nq;
    if (!q) return;
    qsort(Q, q, sizeof(block *), blkcmp);
    if (*na + q > *cap) { while (*na + q > *cap) *cap *= 2; A = *Ap = realloc(A, *cap * sizeof(block *)); }
    int i = *na - 1, j = q - 1, o = *na + q - 1;
    while (j >= 0) { if (i >= 0 && blkbefore(Q[j], A[i])) A[o--] = A[i--]; else A[o--] = Q[j--]; }
    *na += q;
}
static void wsettle(world *W) { merge(&W->A, &W->na, &W->acap, W->Q, W->nq, 1); W->nq = 0; }

/* a block has just gone from no flies to some: queue it for its band's list */
static int band_of(world *W, int by) { int lo = 0, hi = W->nth - 1; while (lo < hi) { int m = (lo + hi + 1) / 2; if (W->B[m].lo <= by) lo = m; else hi = m - 1; } return lo; }
static void gained(ctx *C, block *B) {
    if (atomic_exchange_explicit(&B->inA, 1, memory_order_relaxed)) return;
    world *W = C->W;
    if (C->band < 0) { if (W->nq == W->qcap) { W->qcap *= 2; W->Q = realloc(W->Q, W->qcap * sizeof(block *)); } W->Q[W->nq++] = B; return; }
    band *D = &W->B[band_of(W, B->by)];
    pthread_mutex_lock(&D->qm);
    if (D->nq == D->qcap) { D->qcap *= 2; D->Q = realloc(D->Q, D->qcap * sizeof(block *)); }
    D->Q[D->nq++] = B;
    pthread_mutex_unlock(&D->qm);
}

#define LOC(x, y) unsigned ux = (unsigned)((x) + OFS), uy = (unsigned)((y) + OFS); int bx_ = (int)(ux >> BXS), by_ = (int)(uy >> BYS); \
                  int r_ = (int)(uy & (BH - 1)), c_ = (int)(ux & (BW - 1)), i_ = (r_ << BXS) | c_
static inline int sget(ctx *C, int x, int y) { LOC(x, y); block *B = bget(C, bx_, by_); (void)r_; (void)c_; return B ? B->v[i_] : 0; }
static inline void putfly(ctx *C, int x, int y, int code, int later, int frame) {
    LOC(x, y); block *B = bmake(C, bx_, by_);
    if (B->v[i_] <= 0) { atomic_fetch_add_explicit(&B->nused, 1, memory_order_relaxed); if (!atomic_fetch_add_explicit(&B->nfly, 1, memory_order_relaxed)) gained(C, B); B->fm[r_] |= (mask)1 << c_; }
    B->v[i_] = (signed char)code;
    if (later) { if (B->mvf[r_] != frame) { B->mvf[r_] = frame; B->mv[r_] = 0; } B->mv[r_] |= (mask)1 << c_; }
}
static inline void clearsq(ctx *C, int x, int y) {
    LOC(x, y); block *B = bget(C, bx_, by_); if (!B || !B->v[i_]) return;
    if (B->v[i_] > 0) { B->fm[r_] &= ~((mask)1 << c_); B->nfly--; }
    B->v[i_] = 0; B->nused--;
}

static inline void act(ctx *C, block *B, int r, int c, int frame) {
    int x = B->bx * BW - OFS + c, y = B->by * BH - OFS + r;
    int v = B->v[(r << BXS) | c] - 1, k = v / 5, d = v % 5;
    int pref = k == 0 ? LEFTOF[d] : RIGHTOF[d], other = k == 0 ? RIGHTOF[d] : LEFTOF[d];
    int tries[2] = {pref, d};
    for (int q = 0; q < 2; q++) {
        int nd = tries[q], nr = r + SY[nd], nc = c + SX[nd], inside = nr >= 0 && nr < BH && nc >= 0 && nc < BW;
        if (inside ? !B->v[(nr << BXS) | nc] : !sget(C, x + SX[nd], y + SY[nd])) {
            int code = 1 + 5 * k + nd, later = (nd == 3 || nd == 4);
            B->v[(r << BXS) | c] = 0; B->fm[r] &= ~((mask)1 << c);
            if (inside) {                    /* the block's counts do not change */
                int i = (nr << BXS) | nc; B->v[i] = (signed char)code; B->fm[nr] |= (mask)1 << nc;
                if (later) { if (B->mvf[nr] != frame) { B->mvf[nr] = frame; B->mv[nr] = 0; } B->mv[nr] |= (mask)1 << nc; }
            } else {
                atomic_fetch_sub_explicit(&B->nfly, 1, memory_order_relaxed); atomic_fetch_sub_explicit(&B->nused, 1, memory_order_relaxed);
                putfly(C, x + SX[nd], y + SY[nd], code, later, frame);
            }
            return;
        }
    }
    B->v[(r << BXS) | c] = (signed char)(1 + 5 * k + other);
}
/* one row of blocks (entries s..e-1 of A, all with the same by) */
static inline void blockrow(ctx *C, block **A, int s, int e, int frame) {
    for (int r = 0; r < BH; r++)
        for (int j = s; j < e; j++) {
            block *B = A[j];
            unsigned f = B->fm[r];
            if (B->mvf[r] == frame) f &= ~(unsigned)B->mv[r];
            while (f) { int c = __builtin_ctz(f); f &= f - 1; act(C, B, r, c, frame); }
        }
}
static void step1(ctx *C, int frame) {               /* one frame, one thread */
    world *W = C->W; wsettle(W);
    block **A = W->A; int n = W->na;
    for (int s = 0; s < n; ) { int e = s; while (e < n && A[e]->by == A[s]->by) e++; blockrow(C, A, s, e, frame); s = e; }
}

/* ---------- the threads ---------- */
static double now_s(void) { struct timespec ts; clock_gettime(CLOCK_MONOTONIC, &ts); return ts.tv_sec + 1e-9 * ts.tv_nsec; }
static int stats_on = -1;
static inline void waitfor(_Atomic int *x, int t) {
    int spins = 0;
    while (atomic_load_explicit(x, memory_order_acquire) < t) { if (++spins > 200) { sched_yield(); spins = 0; } }
}
static void bsettle(band *D) {
    pthread_mutex_lock(&D->qm);
    merge(&D->A, &D->na, &D->cap, D->Q, D->nq, 0); D->nq = 0;
    pthread_mutex_unlock(&D->qm);
}
static void evalp(ctx *C, probe *P) {
    int all = 1, none = 1;
    for (int i = 0; i < P->n; i++) { int v = sget(C, P->xy[2 * i], P->xy[2 * i + 1]); if (v != P->code[i]) all = 0; if (v > 0) none = 0; }
    P->res = all ? 1 : none ? 0 : -1;
}
/* give this thread's band blocks of its own (on a machine with several memory controllers, the memory a thread
 * first writes is usually placed near it).  All threads do this before any steps, then wait for each other. */
static void rehome(ctx *C, int b) {
    world *W = C->W; band *D = &W->B[b];
    for (int k = 0; k < D->na; k++) {                    /* the blocks holding flies (inA), and their list entries */
        block *B = D->A[k];
        page *Pg = pfind(C, B->bx >> PGS, B->by >> PGS, 0);
        block *N = malloc(sizeof(block)); memcpy(N, B, sizeof(block));
        atomic_store_explicit(&Pg->s[((B->by & (PG - 1)) << PGS) | (B->bx & (PG - 1))], N, memory_order_relaxed);
        D->A[k] = N; free(B);
    }
    int64_t lo = D->lo == INT32_MIN ? INT64_MIN : D->lo, hi = D->hi == INT32_MAX ? INT64_MAX : D->hi;
    for (int i = 0; i < W->npl; i++) {                   /* the others (walls only, or empty) */
        int py = (int)(int32_t)(uint32_t)((W->pkey[i] - 1) & 0xffffffff);
        if ((int64_t)py * PG + PG <= lo || (int64_t)py * PG >= hi) continue;
        page *Pg = W->plist[i];
        for (int j = 0; j < PG * PG; j++) {
            int64_t by = (int64_t)py * PG + (j >> PGS);          /* from the slot: never look at another band's blocks */
            if (by < lo || by >= hi) continue;
            block *B = atomic_load_explicit(&Pg->s[j], memory_order_relaxed);
            if (!B || B->inA) continue;
            block *N = malloc(sizeof(block)); memcpy(N, B, sizeof(block));
            atomic_store_explicit(&Pg->s[j], N, memory_order_relaxed); free(B);
        }
    }
}
static void barrier(world *W) {                      /* all threads wait here for each other (macOS has no pthread_barrier) */
    pthread_mutex_lock(&W->gm);
    int g = W->gbar;
    if (++W->nbar == W->nth) { W->nbar = 0; W->gbar++; pthread_cond_broadcast(&W->dc); }
    else while (W->gbar == g) pthread_cond_wait(&W->dc, &W->gm);
    pthread_mutex_unlock(&W->gm);
}
static void run_band(ctx *C, int b) {
    world *W = C->W; band *D = &W->B[b]; int last = b == W->nth - 1, F0 = W->frame, T0 = W->tnow, ih = 0, ie = 0;
    int st = 1; double t0 = now_s(), t1;
    D->t_work = D->t_up = D->t_down = D->t_set = 0;
#define TICK(acc) if (st) { t1 = now_s(); D->acc += t1 - t0; t0 = t1; }
    if (W->rehome) { rehome(C, b); barrier(W); C->ck = 0; C->cp = NULL; }
    TICK(t_set)
    for (int t = 1; t <= W->nf; t++) {
        int frame = F0 + t;
        if (b > 0) waitfor(&W->B[b - 1].all_done, t);
        TICK(t_up)
        bsettle(D);
        TICK(t_set)
        block **A = D->A; int n = D->na, s = 0;
        int lastrow = last ? INT32_MAX : D->hi - 1;
        /* the first row of blocks */
        int e = s; while (e < n && A[e]->by == D->lo) e++;
        blockrow(C, A, s, e, frame); s = e;
        while (ih < D->nph && D->ph[ih]->t == T0 + t) evalp(C, D->ph[ih++]);   /* reads reaching up to the band above */
        atomic_store_explicit(&D->top_done, t, memory_order_release);
        /* the rows in between */
        while (s < n && A[s]->by < lastrow) { e = s; while (e < n && A[e]->by == A[s]->by) e++; blockrow(C, A, s, e, frame); s = e; }
        TICK(t_work)
        /* the last row of blocks: after the band below has finished its first row of blocks of the previous frame */
        if (!last) {
            waitfor(&W->B[b + 1].top_done, t - 1);
            TICK(t_down)
            bsettle(D); A = D->A; n = D->na;
            TICK(t_set)
            s = 0; while (s < n && A[s]->by < lastrow) s++;
            e = s; while (e < n && A[e]->by == lastrow) e++;
            blockrow(C, A, s, e, frame);
        }
        while (ie < D->npe && D->pe[ie]->t == T0 + t) evalp(C, D->pe[ie++]);
        atomic_store_explicit(&D->all_done, t, memory_order_release);
        TICK(t_work)
    }
#undef TICK
}
/* Keep each thread on one CPU for the whole run (Linux).  The memory a thread first writes is placed near its
 * CPU (rehome), and its band stays its own from step to step; a thread that the system moved to another socket
 * between steps would reach all of its memory from afar.  CPUs are taken socket by socket, so neighbouring bands
 * share a socket.  This changes where threads run, never what they compute. */
#ifdef __linux__
#include <sched.h>
static int pkg_of(int cpu) {
    char path[128]; snprintf(path, sizeof path, "/sys/devices/system/cpu/cpu%d/topology/physical_package_id", cpu);
    FILE *f = fopen(path, "r"); int p = 0; if (f) { if (fscanf(f, "%d", &p) != 1) p = 0; fclose(f); } return p;
}
static void pin(int b) {
    if (getenv("BD_NO_PIN")) return;
    cpu_set_t set; CPU_ZERO(&set);
    if (sched_getaffinity(0, sizeof set, &set)) return;
    int cpus[CPU_SETSIZE], key[CPU_SETSIZE], n = 0;
    for (int c = 0; c < CPU_SETSIZE; c++) if (CPU_ISSET(c, &set)) { cpus[n] = c; key[n] = pkg_of(c) * CPU_SETSIZE + c; n++; }
    if (!n) return;
    for (int i = 1; i < n; i++) for (int j = i; j > 0 && key[j] < key[j - 1]; j--) {   /* by socket, then number */
        int t = key[j]; key[j] = key[j - 1]; key[j - 1] = t; t = cpus[j]; cpus[j] = cpus[j - 1]; cpus[j - 1] = t;
    }
    cpu_set_t one; CPU_ZERO(&one); CPU_SET(cpus[b % n], &one);
    pthread_setaffinity_np(pthread_self(), sizeof one, &one);
}
#else
static void pin(int b) { (void)b; }
#endif
static void *thread_main(void *arg) {
    ctx C = *(ctx *)arg; free(arg); world *W = C.W; int gen = 0;
    pin(C.band);
    for (;;) {
        pthread_mutex_lock(&W->gm);
        while (W->gen == gen && !W->quit) pthread_cond_wait(&W->gc, &W->gm);
        if (W->quit) { pthread_mutex_unlock(&W->gm); return NULL; }
        gen = W->gen; pthread_mutex_unlock(&W->gm);
        C.ck = 0; C.cp = NULL;
        run_band(&C, C.band);
        pthread_mutex_lock(&W->gm); W->ndone++; pthread_cond_broadcast(&W->dc); pthread_mutex_unlock(&W->gm);
    }
}
/* cut the blocks holding flies into nth bands of about equal work; every band but the first and last (which reach
 * to -inf and +inf) at least 2 rows of blocks tall.  A block's work is its flies times the time a fly took in the
 * band that held it in the last step (threads on a busier socket, say, are slower; with no timing yet, all equal).
 * Where the cuts fall changes only which thread moves which flies, never what they do. */
static void partition(world *W) {
    int n = W->na; double tot = 0, acc = 0;
    double *wt = malloc((n + 1) * sizeof(double));
    for (int i = 0; i < n; i++) {
        double c = 1;
        if (W->cost) { int ob = band_of(W, W->A[i]->by); c = W->cost[ob]; }
        wt[i] = W->A[i]->nfly * c; tot += wt[i];
    }
    int s = 0, lo = INT32_MIN;
    for (int b = 0; b < W->nth; b++) {
        band *D = &W->B[b]; D->nq = 0;
        atomic_store(&D->top_done, 0); atomic_store(&D->all_done, 0);
        int hi;
        if (b == W->nth - 1) hi = INT32_MAX;
        else {
            double goal = tot * (b + 1) / W->nth; int e = s;
            while (e < n && acc + wt[e] <= goal) acc += wt[e++];
            hi = e < n ? W->A[e]->by : (n ? W->A[n - 1]->by + 1 : 0);
            if (lo != INT32_MIN && hi < lo + 2) hi = lo + 2;
            if (lo == INT32_MIN && n && hi <= W->A[0]->by) hi = W->A[0]->by + 1;
        }
        int e = s; while (e < n && W->A[e]->by < hi) e++;
        acc = 0; for (int i = 0; i < e; i++) acc += wt[i];
        D->hi = hi; D->lo = lo;
        if (D->cap < e - s + 1) { D->cap = (e - s + 1) * 2; D->A = realloc(D->A, D->cap * sizeof(block *)); }
        memcpy(D->A, W->A + s, (e - s) * sizeof(block *)); D->na = e - s;
        D->nfl = 0; for (int i = s; i < e; i++) D->nfl += W->A[i]->nfly;
        s = e; lo = hi;
    }
    free(wt);
}

/* ---------- the API (as world.c, prefixed wm_) ---------- */
static ctx api(world *W) { ctx C = {W, 0, NULL, -1}; return C; }
void *wm_new(int nth) {
    world *W = calloc(1, sizeof(world));
    W->tk = calloc(TOPN, sizeof(int64_t)); W->tp = calloc(TOPN, sizeof(page *));
    W->acap = 256; W->A = malloc(W->acap * sizeof(block *)); W->qcap = 256; W->Q = malloc(W->qcap * sizeof(block *));
    W->frame = 1; W->nth = nth < 1 ? 1 : nth;
    pthread_mutex_init(&W->pm, NULL);
    if (W->nth > 1) {
        W->B = calloc(W->nth, sizeof(band)); W->th = calloc(W->nth, sizeof(pthread_t));
        pthread_mutex_init(&W->gm, NULL); pthread_cond_init(&W->gc, NULL); pthread_cond_init(&W->dc, NULL);
        for (int b = 0; b < W->nth; b++) {
            band *D = &W->B[b]; D->cap = 256; D->A = malloc(D->cap * sizeof(block *)); D->qcap = 256; D->Q = malloc(D->qcap * sizeof(block *));
            pthread_mutex_init(&D->qm, NULL);
            ctx *C = malloc(sizeof(ctx)); C->W = W; C->ck = 0; C->cp = NULL; C->band = b;
            pthread_create(&W->th[b], NULL, thread_main, C);
        }
    }
    return W;
}
void wm_free(void *p) {
    world *W = p;
    if (W->nth > 1) {
        pthread_mutex_lock(&W->gm); W->quit = 1; pthread_cond_broadcast(&W->gc); pthread_mutex_unlock(&W->gm);
        for (int b = 0; b < W->nth; b++) { pthread_join(W->th[b], NULL); free(W->B[b].A); free(W->B[b].Q); free(W->B[b].ph); free(W->B[b].pe); }
        free(W->B); free(W->th);
    }
    for (int i = 0; i < W->npl; i++) {
        page *P = W->plist[i];
        for (int j = 0; j < PG * PG; j++) { block *B = atomic_load(&P->s[j]); if (B) free(B); }
        free(P);
    }
    for (int i = 0; i < W->np; i++) { free(W->P[i].xy); free(W->P[i].code); }
    free(W->P); free(W->plist); free(W->pkey); free(W->cost);
    free((void *)W->tk); free((void *)W->tp); free(W->A); free(W->Q); free(W);
}
int wm_count(void *p) { return ((world *)p)->nflies; }
int wm_get(void *p, int x, int y) { ctx C = api(p); return sget(&C, x, y); }
int wm_add_fly(void *p, int x, int y, int k, int d) {
    world *W = p; ctx C = api(W); int v = sget(&C, x, y);
    if (v == -2) return -2;
    if (v <= 0) W->nflies++;
    putfly(&C, x, y, 1 + 5 * k + d, 0, 0); return 0;
}
int wm_remove_fly(void *p, int x, int y) { world *W = p; ctx C = api(W); if (sget(&C, x, y) <= 0) return 0; clearsq(&C, x, y); W->nflies--; return 1; }
int wm_add_walls(void *p, int n, const int *xy) {
    world *W = p; ctx C = api(W); int bad = 0;
    for (int i = 0; i < n; i++) {
        int x = xy[2 * i], y = xy[2 * i + 1], v = sget(&C, x, y);
        if (v > 0) bad++;
        else if (v != -2) { LOC(x, y); block *B = bmake(&C, bx_, by_); (void)r_; (void)c_; B->v[i_] = -2; B->nused++; }
    }
    return bad;
}
void wm_remove_walls(void *p, int n, const int *xy) {
    world *W = p; ctx C = api(W);
    for (int i = 0; i < n; i++) if (sget(&C, xy[2 * i], xy[2 * i + 1]) == -2) clearsq(&C, xy[2 * i], xy[2 * i + 1]);
}
static int flies_in(world *W, int x0, int y0, int x1, int y1, int *out) {
    int m = 0; wsettle(W);
    for (int s = 0; s < W->na; s++) {
        block *B = W->A[s];
        int bx0 = B->bx * BW - OFS, by0 = B->by * BH - OFS;
        if (bx0 > x1 || bx0 + BW - 1 < x0 || by0 > y1 || by0 + BH - 1 < y0) continue;
        for (int r = 0; r < BH; r++) {
            unsigned f = B->fm[r];
            while (f) {
                int c = __builtin_ctz(f); f &= f - 1;
                int x = bx0 + c, y = by0 + r;
                if (x < x0 || x > x1 || y < y0 || y > y1) continue;
                if (out) { int v = B->v[(r << BXS) | c] - 1; out[4 * m] = x; out[4 * m + 1] = y; out[4 * m + 2] = v / 5; out[4 * m + 3] = v % 5; }
                m++;
            }
        }
    }
    return m;
}
int wm_region(void *p, int x0, int y0, int x1, int y1, int *out) { return flies_in(p, x0, y0, x1, y1, out); }
int wm_region_count(void *p, int x0, int y0, int x1, int y1) { return flies_in(p, x0, y0, x1, y1, NULL); }
int wm_region_walls(void *p, int x0, int y0, int x1, int y1, int *out) {
    ctx C = api(p); int m = 0;
    for (int y = y0; y <= y1; y++) for (int x = x0; x <= x1; x++) if (sget(&C, x, y) == -2) { out[2 * m] = x; out[2 * m + 1] = y; m++; }
    return m;
}
int wm_dump(void *p, int *out) { return flies_in(p, -OFS, -OFS, OFS, OFS, out); }
static int pcmp(const void *a, const void *b) { const probe *p = a, *q = b; return p->t < q->t ? -1 : p->t > q->t ? 1 : p->id < q->id ? -1 : p->id > q->id; }
static void padd(probe ***L, int *n, int *cap, probe *P) { if (*n == *cap) { *cap = *cap ? 2 * *cap : 64; *L = realloc(*L, *cap * sizeof(probe *)); } (*L)[(*n)++] = P; }
int wm_step(void *p, int frames) {
    world *W = p; if (frames <= 0) return 0;
    if (!W->psorted) {                                   /* reads not yet due, by time (collected ones stay in front) */
        qsort(W->P + W->pnext, W->np - W->pnext, sizeof(probe), pcmp); W->psorted = 1;
        if (W->pnext < W->np && W->P[W->pnext].t <= W->tnow) return -1;     /* a read in the past */
    }
    int T0 = W->tnow, pend = W->pnext;
    while (pend < W->np && W->P[pend].t <= T0 + frames) pend++;
    if (W->nth == 1) {
        ctx C = api(W); int i = W->pnext;
        for (int t = 1; t <= frames; t++) { step1(&C, ++W->frame); while (i < pend && W->P[i].t == T0 + t) evalp(&C, &W->P[i++]); }
    } else {
        wsettle(W);
        partition(W);
        for (int i = W->pnext; i < pend; i++) {          /* each read to the band holding the row below it */
            probe *P = &W->P[i];
            int rb = (int)((unsigned)(P->y1 + 1 + OFS) >> BYS), b = band_of(W, rb); band *D = &W->B[b];
            if (D->lo != INT32_MIN && (int64_t)P->y0 + OFS <= (int64_t)D->lo * BH) padd(&D->ph, &D->nph, &D->cph, P);
            else padd(&D->pe, &D->npe, &D->cpe, P);
        }
        W->nf = frames;
        if (stats_on < 0) stats_on = getenv("BD_STATS") != NULL;
        double ts0 = stats_on ? now_s() : 0;
        pthread_mutex_lock(&W->gm); W->ndone = 0; W->gen++; pthread_cond_broadcast(&W->gc);
        while (W->ndone < W->nth) pthread_cond_wait(&W->dc, &W->gm);
        pthread_mutex_unlock(&W->gm);
        {   /* each band's time per fly, for the next cut (averaged with the last, so the cuts settle rather than swing) */
            if (!W->cost) { W->cost = malloc(W->nth * sizeof(double)); for (int b = 0; b < W->nth; b++) W->cost[b] = -1; }
            double mean = 0; int m = 0;
            for (int b = 0; b < W->nth; b++) if (W->B[b].nfl > 0 && W->B[b].t_work > 0) { mean += W->B[b].t_work / W->B[b].nfl; m++; }
            mean = m ? mean / m : 1;
            for (int b = 0; b < W->nth; b++) {
                band *D = &W->B[b]; double c = (D->nfl > 0 && D->t_work > 0) ? D->t_work / D->nfl : mean;
                c /= mean;                                   /* relative: 1 is an average band */
                W->cost[b] = W->cost[b] < 0 ? c : 0.5 * (W->cost[b] + c);
            }
        }
        if (stats_on) {
            /* per band: flies, blocks, seconds working / waiting for the band above / below / settling lists */
            fprintf(stderr, "bdstats step %d frames, %.1f s:", frames, now_s() - ts0);
            for (int b = 0; b < W->nth; b++) { band *D = &W->B[b];
                fprintf(stderr, " [%d %ld %d w%.1f u%.1f d%.1f s%.1f]", b, D->nfl, D->na, D->t_work, D->t_up, D->t_down, D->t_set); }
            fprintf(stderr, "\n");
        }
        W->rehome = 0;
        W->frame += frames;
        /* back to one list: the bands' lists in order, plus everything queued */
        W->na = 0; W->nq = 0;
        for (int b = 0; b < W->nth; b++) {
            band *D = &W->B[b];
            for (int i = 0; i < D->na; i++) { if (W->na == W->acap) { W->acap *= 2; W->A = realloc(W->A, W->acap * sizeof(block *)); } W->A[W->na++] = D->A[i]; }
            for (int i = 0; i < D->nq; i++) { if (W->nq == W->qcap) { W->qcap *= 2; W->Q = realloc(W->Q, W->qcap * sizeof(block *)); } W->Q[W->nq++] = D->Q[i]; }
            D->na = D->nq = D->nph = D->npe = 0;
        }
        wsettle(W);
    }
    W->tnow += frames; W->pnext = pend;
    return 0;
}
void wm_set_time(void *p, int t) { ((world *)p)->tnow = t; }
int wm_get_time(void *p) { return ((world *)p)->tnow; }
void wm_rehome(void *p) { world *W = p; if (W->nth > 1) W->rehome = 1; }
/* a read: at the end of frame t (t > the current time), do squares xy[0..n) hold flies code[0..n) (1), no flies (0),
 * or anything else (-1)?  The squares must lie within 3 rows (the reads are made inside the threads' wave, which
 * is exact for such reads: see run_band).  Returns 0, or -1 if refused. */
int wm_probe(void *p, int t, int n, const int *xy, const int *code, int id) {
    world *W = p; if (t <= W->tnow || n < 1) return -1;
    int y0 = xy[1], y1 = xy[1];
    for (int i = 1; i < n; i++) { if (xy[2 * i + 1] < y0) y0 = xy[2 * i + 1]; if (xy[2 * i + 1] > y1) y1 = xy[2 * i + 1]; }
    if (y1 - y0 > 2) return -1;
    if (W->np == W->pcap) { W->pcap = W->pcap ? 2 * W->pcap : 1024; W->P = realloc(W->P, W->pcap * sizeof(probe)); }
    probe *P = &W->P[W->np++];
    P->t = t; P->n = n; P->id = id; P->res = -2; P->y0 = y0; P->y1 = y1;
    P->xy = malloc(2 * n * sizeof(int)); memcpy(P->xy, xy, 2 * n * sizeof(int));
    P->code = malloc(n * sizeof(int)); memcpy(P->code, code, n * sizeof(int));
    W->psorted = 0; return 0;
}
/* the reads made since the last call: their ids and results */
int wm_probe_results(void *p, int *ids, int *res, int max) {
    world *W = p; int m = 0;
    while (W->pdone < W->pnext && m < max) { ids[m] = W->P[W->pdone].id; res[m] = W->P[W->pdone].res; W->pdone++; m++; }
    return m;
}
int wm_probe_pending(void *p) { world *W = p; return W->np - W->pnext; }
int wm_add_flies(void *p, int n, const int *f) {    /* n flies (x, y, kind, direction); returns how many fell on walls */
    int bad = 0; for (int i = 0; i < n; i++) if (wm_add_fly(p, f[4 * i], f[4 * i + 1], f[4 * i + 2], f[4 * i + 3])) bad++;
    return bad;
}
int wm_threads(void *p) { return ((world *)p)->nth; }
/* remove every fly (to load a saved state in their place) */
void wm_clear_flies(void *p) {
    world *W = p; wsettle(W);
    for (int i = 0; i < W->na; i++) {
        block *B = W->A[i];
        for (int j = 0; j < BW * BH; j++) if (B->v[j] > 0) { B->v[j] = 0; B->nused--; }
        B->nfly = 0; memset(B->fm, 0, sizeof B->fm);
    }
    W->nflies = 0; wsettle(W);
}
void wm_compact(void *p) {        /* free blocks with nothing in them (pages are kept) */
    world *W = p; wsettle(W);
    for (int i = 0; i < W->npl; i++) {
        page *P = W->plist[i];
        for (int j = 0; j < PG * PG; j++) { block *B = atomic_load(&P->s[j]); if (B && !B->nused && !B->inA) { free(B); atomic_store(&P->s[j], NULL); } }
    }
}

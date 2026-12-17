/* world.c -- a persistent cave for long runs: the same fly rules as flies.c, but the flies and walls stay in C
 * between calls, so a run that places and removes structures every few frames does not copy the whole cave in
 * and out each time.  bd_simulate (flies.c) remains the reference; checks/check_world.py compares the two.
 *
 * Layout: the cave is stored in blocks of 16 x 4 squares, found through a hash of block coordinates.  A square
 * holds 0 (empty), -2 (wall) or 1 + 5*kind + direction (a fly), and each row of a block has a bit mask of where
 * its flies are.  The blocks that hold flies are also kept in a list sorted in reading order.  (Small blocks:
 * the run is limited by memory traffic, and the flies are sparse, about 4 to a 64 x 16 area.)
 *
 * A frame visits the flies in reading order (top row first, each row left to right) by walking that list one
 * band of 4 rows at a time, row by row, block by block, taking each row's flies from its mask.  Every fly acts
 * once, in the reading order of the positions at the start of the frame, exactly as in flies.c: a fly that
 * moves right or down, to a square the walk has not reached yet, is marked so the walk skips it this frame.
 * Copyright (c) 2026 Soroush Hajizadeh and Michael S. Lawrence.  MIT license. */
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

static const int SX[5] = {0, -1, 0, 1, 0}, SY[5] = {0, 0, -1, 0, 1};
static const int LEFTOF[5] = {0, 4, 1, 2, 3};
static const int RIGHTOF[5] = {0, 2, 3, 4, 1};

#ifndef BXS
#define BXS 4
#endif
#ifndef BYS
#define BYS 2
#endif
#define BW (1 << BXS)
#define BH (1 << BYS)
#define OFS (1 << 28)
#if BXS <= 4
typedef uint16_t mask;
#elif BXS == 5
typedef uint32_t mask;
#else
typedef uint64_t mask;
#endif
typedef struct {
    int bx, by, nfly, nused, inA;
    mask fm[BH];                      /* flies in each row */
    mask mv[BH]; int mvf[BH];         /* flies that moved here this frame (valid when mvf == the frame) */
    signed char v[BW * BH];           /* 0 empty, -2 wall, 1 + 5*kind + direction a fly */
} block;

typedef struct {
    int bits; size_t size, used, tomb; int64_t *k; block **b;   /* hash: block coordinates -> block */
    block **A; int na, acap;                                     /* the blocks holding flies, in reading order */
    block **Q; int nq, qcap;                                     /* blocks that have gained flies since A was sorted */
    int frame; int nflies;
    int64_t ck; block *cb;
} world;

static int64_t bkey(int bx, int by) { return ((int64_t)bx << 32) | (uint32_t)by; }
static size_t hsh(const world *W, int64_t k) { uint64_t h = (uint64_t)k * 0x9E3779B97F4A7C15ULL; return (size_t)(h >> (64 - W->bits)); }
#define TOMB ((block *)1)
static inline block *bfind(world *W, int bx, int by) {
    int64_t k = bkey(bx, by);
    if (k == W->ck && W->cb) return W->cb;
    size_t h = hsh(W, k);
    while (W->b[h]) { if (W->b[h] != TOMB && W->k[h] == k) { W->ck = k; W->cb = W->b[h]; return W->b[h]; } h = (h + 1) & (W->size - 1); }
    return NULL;
}
static void rehash(world *W, int bits) {
    size_t on = W->size; int64_t *ok = W->k; block **ob = W->b;
    W->bits = bits; W->size = (size_t)1 << bits; W->used = 0; W->tomb = 0;
    W->k = malloc(W->size * sizeof(int64_t)); W->b = calloc(W->size, sizeof(block *));
    for (size_t i = 0; i < on; i++)
        if (ob[i] && ob[i] != TOMB) {
            size_t h = hsh(W, ok[i]);
            while (W->b[h]) h = (h + 1) & (W->size - 1);
            W->k[h] = ok[i]; W->b[h] = ob[i]; W->used++;
        }
    free(ok); free(ob); W->cb = NULL;
}
static inline int bbefore(const block *a, const block *b) { return a->by < b->by || (a->by == b->by && a->bx < b->bx); }
static block *bmake(world *W, int bx, int by) {
    block *B = bfind(W, bx, by);
    if (B) return B;
    if ((W->used + W->tomb + 1) * 2 > W->size) rehash(W, (W->used + 1) * 4 > W->size ? W->bits + 1 : W->bits);
    int64_t k = bkey(bx, by); size_t h = hsh(W, k); long tomb = -1;
    while (W->b[h]) { if (W->b[h] == TOMB && tomb < 0) tomb = (long)h; h = (h + 1) & (W->size - 1); }
    if (tomb >= 0) { h = (size_t)tomb; W->tomb--; }
    B = calloc(1, sizeof(block)); B->bx = bx; B->by = by;
    W->k[h] = k; W->b[h] = B; W->used++;
    W->ck = k; W->cb = B;
    return B;
}
/* square access: block, index, bit */
#define LOC(x, y) unsigned ux = (unsigned)((x) + OFS), uy = (unsigned)((y) + OFS); int bx_ = (int)(ux >> BXS), by_ = (int)(uy >> BYS); \
                  int r_ = (int)(uy & (BH - 1)), c_ = (int)(ux & (BW - 1)), i_ = (r_ << BXS) | c_
static inline int sget(world *W, int x, int y) { LOC(x, y); block *B = bfind(W, bx_, by_); return B ? B->v[i_] : 0; }
static inline void gained(world *W, block *B) {     /* B has just gone from no flies to some */
    if (B->inA) return;
    B->inA = 1; if (W->nq == W->qcap) { W->qcap *= 2; W->Q = realloc(W->Q, W->qcap * sizeof(block *)); } W->Q[W->nq++] = B;
}
static int blkcmp(const void *a, const void *b) { const block *p = *(block *const *)a, *q = *(block *const *)b; return bbefore(p, q) ? -1 : bbefore(q, p) ? 1 : 0; }
static void settle(world *W) {                       /* A: drop blocks left without flies, merge in the new ones */
    int m = 0;
    for (int i = 0; i < W->na; i++) { block *B = W->A[i]; if (B->nfly) W->A[m++] = B; else B->inA = 0; }
    W->na = m;
    if (W->nq) {
        int q = 0;
        for (int i = 0; i < W->nq; i++) { block *B = W->Q[i]; if (B->nfly) W->Q[q++] = B; else B->inA = 0; }
        qsort(W->Q, q, sizeof(block *), blkcmp);
        if (W->na + q > W->acap) { while (W->na + q > W->acap) W->acap *= 2; W->A = realloc(W->A, W->acap * sizeof(block *)); }
        int i = W->na - 1, j = q - 1, o = W->na + q - 1;
        while (j >= 0) { if (i >= 0 && bbefore(W->Q[j], W->A[i])) W->A[o--] = W->A[i--]; else W->A[o--] = W->Q[j--]; }
        W->na += q; W->nq = 0;
    }
}
static inline void setwall(world *W, int x, int y) { LOC(x, y); block *B = bmake(W, bx_, by_); if (!B->v[i_]) B->nused++; B->v[i_] = -2; }
static inline void clearsq(world *W, int x, int y) {
    LOC(x, y); block *B = bfind(W, bx_, by_); if (!B || !B->v[i_]) return;
    if (B->v[i_] > 0) { B->fm[r_] &= ~((mask)1 << c_); B->nfly--; W->nflies--; }
    B->v[i_] = 0; B->nused--;
}
static inline void putfly(world *W, int x, int y, int code, int later) {   /* square must be empty or this fly's */
    LOC(x, y); block *B = bmake(W, bx_, by_);
    if (B->v[i_] <= 0) { B->nused++; if (!B->nfly++) gained(W, B); W->nflies++; B->fm[r_] |= (mask)1 << c_; }
    B->v[i_] = (signed char)code;
    if (later) { if (B->mvf[r_] != W->frame) { B->mvf[r_] = W->frame; B->mv[r_] = 0; } B->mv[r_] |= (mask)1 << c_; }
}

void *w_new(void) {
    world *W = calloc(1, sizeof(world));
    W->bits = 10; W->size = (size_t)1 << W->bits; W->k = malloc(W->size * sizeof(int64_t)); W->b = calloc(W->size, sizeof(block *));
    W->acap = 256; W->A = malloc(W->acap * sizeof(block *)); W->qcap = 256; W->Q = malloc(W->qcap * sizeof(block *));
    W->frame = 1;
    return W;
}
void w_free(void *p) {
    world *W = p;
    for (size_t i = 0; i < W->size; i++) if (W->b[i] && W->b[i] != TOMB) free(W->b[i]);
    free(W->k); free(W->b); free(W->A); free(W->Q); free(W);
}
int w_count(void *p) { return ((world *)p)->nflies; }
int w_get(void *p, int x, int y) { return sget((world *)p, x, y); }
int w_add_fly(void *p, int x, int y, int k, int d) {
    world *W = p; if (sget(W, x, y) == -2) return -2;
    putfly(W, x, y, 1 + 5 * k + d, 0); return 0;
}
int w_remove_fly(void *p, int x, int y) { world *W = p; if (sget(W, x, y) <= 0) return 0; clearsq(W, x, y); return 1; }
int w_add_walls(void *p, int n, const int *xy) {
    world *W = p; int bad = 0;
    for (int i = 0; i < n; i++) { int v = sget(W, xy[2 * i], xy[2 * i + 1]); if (v > 0) bad++; else if (v != -2) setwall(W, xy[2 * i], xy[2 * i + 1]); }
    return bad;
}
void w_remove_walls(void *p, int n, const int *xy) {
    world *W = p;
    for (int i = 0; i < n; i++) if (sget(W, xy[2 * i], xy[2 * i + 1]) == -2) clearsq(W, xy[2 * i], xy[2 * i + 1]);
}
static int flies_in(world *W, int x0, int y0, int x1, int y1, int *out) {   /* out may be NULL: count only */
    int m = 0; settle(W);
    for (int s = 0; s < W->na; s++) {
        block *B = W->A[s];
        int bx0 = B->bx * BW - OFS, by0 = B->by * BH - OFS;
        if (bx0 > x1 || bx0 + BW - 1 < x0 || by0 > y1 || by0 + BH - 1 < y0) continue;
        for (int r = 0; r < BH; r++) {
            unsigned long long f = B->fm[r];
            while (f) {
                int c = __builtin_ctzll(f); f &= f - 1;
                int x = bx0 + c, y = by0 + r;
                if (x < x0 || x > x1 || y < y0 || y > y1) continue;
                if (out) { int v = B->v[(r << BXS) | c] - 1; out[4 * m] = x; out[4 * m + 1] = y; out[4 * m + 2] = v / 5; out[4 * m + 3] = v % 5; }
                m++;
            }
        }
    }
    return m;
}
int w_region(void *p, int x0, int y0, int x1, int y1, int *out) { return flies_in(p, x0, y0, x1, y1, out); }
int w_region_count(void *p, int x0, int y0, int x1, int y1) { return flies_in(p, x0, y0, x1, y1, NULL); }
int w_region_walls(void *p, int x0, int y0, int x1, int y1, int *out) {
    world *W = p; int m = 0;
    for (int y = y0; y <= y1; y++) for (int x = x0; x <= x1; x++) if (sget(W, x, y) == -2) { out[2 * m] = x; out[2 * m + 1] = y; m++; }
    return m;
}
int w_dump(void *p, int *out) { return flies_in(p, -OFS, -OFS, OFS, OFS, out); }

static inline void act(world *W, block *B, int r, int c) {
    int x = B->bx * BW - OFS + c, y = B->by * BH - OFS + r;
    int v = B->v[(r << BXS) | c] - 1, k = v / 5, d = v % 5;
    int pref = k == 0 ? LEFTOF[d] : RIGHTOF[d], other = k == 0 ? RIGHTOF[d] : LEFTOF[d];
    int tries[2] = {pref, d};
    for (int q = 0; q < 2; q++) {
        int nd = tries[q], nr = r + SY[nd], nc = c + SX[nd], free_;
        block *T = B;
        if (nr >= 0 && nr < BH && nc >= 0 && nc < BW) free_ = !B->v[(nr << BXS) | nc];
        else { T = NULL; free_ = !sget(W, x + SX[nd], y + SY[nd]); }
        if (free_) {
            int code = 1 + 5 * k + nd, later = (nd == 3 || nd == 4);
            /* leave the old square */
            B->v[(r << BXS) | c] = 0; B->fm[r] &= ~((mask)1 << c); B->nfly--; B->nused--; W->nflies--;
            if (T) {
                int i = (nr << BXS) | nc; T->v[i] = (signed char)code; T->fm[nr] |= (mask)1 << nc; T->nfly++; T->nused++; W->nflies++;   /* (T == B: it has flies) */
                if (later) { if (T->mvf[nr] != W->frame) { T->mvf[nr] = W->frame; T->mv[nr] = 0; } T->mv[nr] |= (mask)1 << nc; }
            } else putfly(W, x + SX[nd], y + SY[nd], code, later);
            return;
        }
    }
    B->v[(r << BXS) | c] = (signed char)(1 + 5 * k + other);
}
int w_step(void *p, int frames) {
    world *W = p;
    for (int t = 0; t < frames; t++) {
        W->frame++;
        settle(W);
        int ns = W->na; block **A = W->A;                /* (blocks gaining flies during the frame go to Q: only moved flies) */
        for (int s = 0; s < ns; ) {
            int e = s; while (e < ns && A[e]->by == A[s]->by) e++;          /* one band of block rows */
            for (int r = 0; r < BH; r++)
                for (int j = s; j < e; j++) {
                    block *B = A[j]; if (!B->nfly) continue;
                    unsigned long long f = B->fm[r];
                    if (B->mvf[r] == W->frame) f &= ~B->mv[r];
                    while (f) { int c = __builtin_ctzll(f); f &= f - 1; act(W, B, r, c); }
                }
            s = e;
        }
    }
    return 0;
}
void w_compact(void *p) {                               /* free blocks with nothing in them */
    world *W = p; settle(W);
    for (size_t i = 0; i < W->size; i++)
        if (W->b[i] && W->b[i] != TOMB && !W->b[i]->nused && !W->b[i]->inA) { free(W->b[i]); W->b[i] = TOMB; W->used--; W->tomb++; }
    W->cb = NULL;
    if (W->tomb * 4 > W->size) rehash(W, W->bits);
}

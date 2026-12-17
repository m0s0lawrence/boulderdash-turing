/* flies.c -- the Boulder Dash rules for fireflies, butterflies and brick wall, on an unbounded grid.
 *
 * Each frame the cave is scanned in reading order (top row first, each row left to right).  When the scan
 * reaches a fly that has not acted yet this frame, the fly acts once:
 *   a firefly turns left and moves if that square is empty; otherwise it moves straight ahead if that
 *   square is empty; otherwise it turns right and stays put.  A butterfly does the same with left and
 *   right exchanged.  Walls and other flies block moves.
 * A fly that moves to a square later in the scan is not moved again in the same frame.
 * (Here: the order of the scan is fixed at the start of each frame and every fly acts exactly once,
 * which is the same thing.)
 *
 * Directions: 1 left, 2 up, 3 right, 4 down.  Kinds: 0 firefly, 1 butterfly.
 * Copyright (c) 2026 Soroush Hajizadeh and Michael S. Lawrence.  MIT license.
 */
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include "flies.h"

static const int SX[5] = {0, -1, 0, 1, 0}, SY[5] = {0, 0, -1, 0, 1};
static const int LEFTOF[5] = {0, 4, 1, 2, 3};
static const int RIGHTOF[5] = {0, 2, 3, 4, 1};

/* open-addressing hash of occupied squares: value 0 empty, -1 tombstone, -2 wall, else fly index + 1 */
typedef struct { int bits; size_t n; int64_t *k; int *v; } table;
static int64_t key(int x, int y) { return ((int64_t)(x + 1000000000) << 32) | (uint32_t)(y + 1000000000); }
static size_t hsh(const table *T, int64_t k) { uint64_t h = (uint64_t)k * 0x9E3779B97F4A7C15ULL; return (size_t)(h >> (64 - T->bits)); }
static int tget(const table *T, int x, int y) {
    int64_t k = key(x, y); size_t h = hsh(T, k);
    while (T->v[h]) { if (T->v[h] != -1 && T->k[h] == k) return T->v[h]; h = (h + 1) & (T->n - 1); }
    return 0;
}
static void tput(table *T, int x, int y, int v) {
    int64_t k = key(x, y); size_t h = hsh(T, k); long tomb = -1;
    while (T->v[h]) {
        if (T->v[h] != -1 && T->k[h] == k) { T->v[h] = v; return; }
        if (T->v[h] == -1 && tomb < 0) tomb = (long)h;
        h = (h + 1) & (T->n - 1);
    }
    if (tomb >= 0) h = (size_t)tomb;
    T->k[h] = k; T->v[h] = v;
}
static void tdel(table *T, int x, int y) {
    int64_t k = key(x, y); size_t h = hsh(T, k);
    while (T->v[h]) { if (T->v[h] != -1 && T->k[h] == k) { T->v[h] = -1; return; } h = (h + 1) & (T->n - 1); }
}

static const int *SXp, *SYp;            /* for qsort */
static int cmp(const void *a, const void *b) {
    int i = *(const int *)a, j = *(const int *)b;
    if (SYp[i] != SYp[j]) return SYp[i] < SYp[j] ? -1 : 1;
    return SXp[i] < SXp[j] ? -1 : (SXp[i] > SXp[j]);
}

int bd_simulate(int n, int *f, int nw, const int *w, int frames) {
    table T; T.bits = 10; while (((size_t)1 << T.bits) < (size_t)(n + nw) * 4) T.bits++;
    T.n = (size_t)1 << T.bits; T.k = malloc(T.n * sizeof(int64_t)); T.v = calloc(T.n, sizeof(int));
    int *X = malloc((n + 1) * sizeof(int)), *Y = malloc((n + 1) * sizeof(int)), *K = malloc((n + 1) * sizeof(int)), *D = malloc((n + 1) * sizeof(int));
    int *ord = malloc((n + 1) * sizeof(int));
    if (!T.k || !T.v || !X || !Y || !K || !D || !ord) return -1;
    for (int i = 0; i < nw; i++) tput(&T, w[2 * i], w[2 * i + 1], -2);
    for (int i = 0; i < n; i++) {
        X[i] = f[4 * i]; Y[i] = f[4 * i + 1]; K[i] = f[4 * i + 2]; D[i] = f[4 * i + 3];
        if (tget(&T, X[i], Y[i])) return -2;                     /* two things on one square */
        tput(&T, X[i], Y[i], i + 1);
    }
    SXp = X; SYp = Y;
    for (int t = 0; t < frames; t++) {
        for (int i = 0; i < n; i++) ord[i] = i;
        qsort(ord, n, sizeof(int), cmp);                         /* reading order at the start of the frame */
        for (int oi = 0; oi < n; oi++) {
            int i = ord[oi], d = D[i];
            int pref = K[i] == 0 ? LEFTOF[d] : RIGHTOF[d], other = K[i] == 0 ? RIGHTOF[d] : LEFTOF[d];
            int tries[2] = {pref, d}, moved = 0;
            for (int q = 0; q < 2 && !moved; q++) {
                int nd = tries[q], qx = X[i] + SX[nd], qy = Y[i] + SY[nd];
                if (!tget(&T, qx, qy)) { tdel(&T, X[i], Y[i]); X[i] = qx; Y[i] = qy; D[i] = nd; tput(&T, qx, qy, i + 1); moved = 1; }
            }
            if (!moved) D[i] = other;
        }
        /* tombstones pile up: rebuild the table now and then */
        if ((t & 63) == 63) {
            memset(T.v, 0, T.n * sizeof(int));
            for (int i = 0; i < nw; i++) tput(&T, w[2 * i], w[2 * i + 1], -2);
            for (int i = 0; i < n; i++) tput(&T, X[i], Y[i], i + 1);
        }
    }
    for (int i = 0; i < n; i++) { f[4 * i] = X[i]; f[4 * i + 1] = Y[i]; f[4 * i + 2] = K[i]; f[4 * i + 3] = D[i]; }
    free(X); free(Y); free(K); free(D); free(ord); free(T.k); free(T.v);
    return 0;
}

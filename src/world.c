/* world.c -- a persistent cave for long runs: the same fly rules as flies.c, but the flies and walls stay in C
 * between calls, so a run that places and removes structures every few frames does not copy the whole cave in
 * and out each time.  bd_simulate (flies.c) remains the reference; checks/check_world.py compares the two.
 *
 * Each frame the flies act once each in reading order (top row first, each row left to right) of their
 * positions at the start of the frame, exactly as in flies.c.  The order is found by a counting sort on y
 * and an insertion sort on x within each row.
 * Copyright (c) 2026 Michael Lawrence.  MIT license. */
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

static const int SX[5] = {0, -1, 0, 1, 0}, SY[5] = {0, 0, -1, 0, 1};
static const int LEFTOF[5] = {0, 4, 1, 2, 3};
static const int RIGHTOF[5] = {0, 2, 3, 4, 1};

/* hash of occupied squares: v 0 empty, -1 tombstone, -2 wall, else fly index + 1 */
typedef struct {
    int bits; size_t size, used, tomb; int64_t *k; int *v;
    int n, cap; int *X, *Y, *K, *D;
    int *ord, *tmp, *cnt; size_t ncnt;
} world;

static int64_t key(int x, int y) { return ((int64_t)(x + 1000000000) << 32) | (uint32_t)(y + 1000000000); }
static size_t hsh(const world *W, int64_t k) { uint64_t h = (uint64_t)k * 0x9E3779B97F4A7C15ULL; return (size_t)(h >> (64 - W->bits)); }
static int tget(const world *W, int x, int y) {
    int64_t k = key(x, y); size_t h = hsh(W, k);
    while (W->v[h]) { if (W->v[h] != -1 && W->k[h] == k) return W->v[h]; h = (h + 1) & (W->size - 1); }
    return 0;
}
static void rehash(world *W, int bits);
static void tput(world *W, int x, int y, int v) {
    if ((W->used + W->tomb + 1) * 2 > W->size) rehash(W, (W->used + 1) * 4 > W->size ? W->bits + 1 : W->bits);
    int64_t k = key(x, y); size_t h = hsh(W, k); long tomb = -1;
    while (W->v[h]) {
        if (W->v[h] != -1 && W->k[h] == k) { W->v[h] = v; return; }
        if (W->v[h] == -1 && tomb < 0) tomb = (long)h;
        h = (h + 1) & (W->size - 1);
    }
    if (tomb >= 0) { h = (size_t)tomb; W->tomb--; }
    W->k[h] = k; W->v[h] = v; W->used++;
}
static void tdel(world *W, int x, int y) {
    int64_t k = key(x, y); size_t h = hsh(W, k);
    while (W->v[h]) { if (W->v[h] != -1 && W->k[h] == k) { W->v[h] = -1; W->used--; W->tomb++; return; } h = (h + 1) & (W->size - 1); }
}
static void rehash(world *W, int bits) {
    size_t on = W->size; int64_t *ok = W->k; int *ov = W->v;
    W->bits = bits; W->size = (size_t)1 << bits; W->used = 0; W->tomb = 0;
    W->k = malloc(W->size * sizeof(int64_t)); W->v = calloc(W->size, sizeof(int));
    for (size_t i = 0; i < on; i++)
        if (ov[i] && ov[i] != -1) {
            size_t h = hsh(W, ok[i]);
            while (W->v[h]) h = (h + 1) & (W->size - 1);
            W->k[h] = ok[i]; W->v[h] = ov[i]; W->used++;
        }
    free(ok); free(ov);
}

void *w_new(void) {
    world *W = calloc(1, sizeof(world));
    W->bits = 12; W->size = (size_t)1 << W->bits; W->k = malloc(W->size * sizeof(int64_t)); W->v = calloc(W->size, sizeof(int));
    W->cap = 1024; W->X = malloc(W->cap * sizeof(int)); W->Y = malloc(W->cap * sizeof(int)); W->K = malloc(W->cap * sizeof(int)); W->D = malloc(W->cap * sizeof(int));
    W->ord = malloc(W->cap * sizeof(int)); W->tmp = malloc(W->cap * sizeof(int));
    return W;
}
void w_free(void *p) {
    world *W = p; free(W->k); free(W->v); free(W->X); free(W->Y); free(W->K); free(W->D); free(W->ord); free(W->tmp); free(W->cnt); free(W);
}
int w_count(void *p) { return ((world *)p)->n; }
/* 0 empty, -2 wall, else 1 + 5*kind + direction */
int w_get(void *p, int x, int y) {
    world *W = p; int v = tget(W, x, y);
    if (v > 0) return 1 + 5 * W->K[v - 1] + W->D[v - 1];
    return v == -2 ? -2 : 0;
}
/* put a fly (replacing a fly already there); -2 if the square is a wall */
int w_add_fly(void *p, int x, int y, int k, int d) {
    world *W = p; int v = tget(W, x, y);
    if (v == -2) return -2;
    if (v > 0) { W->K[v - 1] = k; W->D[v - 1] = d; return 0; }
    if (W->n == W->cap) {
        W->cap *= 2;
        W->X = realloc(W->X, W->cap * sizeof(int)); W->Y = realloc(W->Y, W->cap * sizeof(int));
        W->K = realloc(W->K, W->cap * sizeof(int)); W->D = realloc(W->D, W->cap * sizeof(int));
        W->ord = realloc(W->ord, W->cap * sizeof(int)); W->tmp = realloc(W->tmp, W->cap * sizeof(int));
    }
    int i = W->n++; W->X[i] = x; W->Y[i] = y; W->K[i] = k; W->D[i] = d; tput(W, x, y, i + 1);
    return 0;
}
int w_remove_fly(void *p, int x, int y) {
    world *W = p; int v = tget(W, x, y);
    if (v <= 0) return 0;
    int i = v - 1, j = W->n - 1;
    tdel(W, x, y);
    if (i != j) { W->X[i] = W->X[j]; W->Y[i] = W->Y[j]; W->K[i] = W->K[j]; W->D[i] = W->D[j]; tput(W, W->X[i], W->Y[i], i + 1); }
    W->n--;
    return 1;
}
/* walls: returns the number of squares that already held a fly (an error the caller reports) */
int w_add_walls(void *p, int n, const int *xy) {
    world *W = p; int bad = 0;
    for (int i = 0; i < n; i++) { int v = tget(W, xy[2 * i], xy[2 * i + 1]); if (v > 0) bad++; else if (v != -2) tput(W, xy[2 * i], xy[2 * i + 1], -2); }
    return bad;
}
void w_remove_walls(void *p, int n, const int *xy) {
    world *W = p;
    for (int i = 0; i < n; i++) if (tget(W, xy[2 * i], xy[2 * i + 1]) == -2) tdel(W, xy[2 * i], xy[2 * i + 1]);
}
/* all flies (4 ints each) inside the box x0..x1, y0..y1; out must hold 4*count ints; returns the count */
int w_region(void *p, int x0, int y0, int x1, int y1, int *out) {
    world *W = p; int m = 0;
    for (int i = 0; i < W->n; i++)
        if (W->X[i] >= x0 && W->X[i] <= x1 && W->Y[i] >= y0 && W->Y[i] <= y1) {
            out[4 * m] = W->X[i]; out[4 * m + 1] = W->Y[i]; out[4 * m + 2] = W->K[i]; out[4 * m + 3] = W->D[i]; m++;
        }
    return m;
}
int w_region_count(void *p, int x0, int y0, int x1, int y1) {
    world *W = p; int m = 0;
    for (int i = 0; i < W->n; i++) if (W->X[i] >= x0 && W->X[i] <= x1 && W->Y[i] >= y0 && W->Y[i] <= y1) m++;
    return m;
}
/* the wall squares inside the box (2 ints each); out must hold 2*(box area) ints; returns the count */
int w_region_walls(void *p, int x0, int y0, int x1, int y1, int *out) {
    world *W = p; int m = 0;
    for (int y = y0; y <= y1; y++) for (int x = x0; x <= x1; x++) if (tget(W, x, y) == -2) { out[2 * m] = x; out[2 * m + 1] = y; m++; }
    return m;
}
static void order(world *W) {
    int n = W->n; if (!n) return;
    int ymin = W->Y[0], ymax = W->Y[0];
    for (int i = 1; i < n; i++) { if (W->Y[i] < ymin) ymin = W->Y[i]; if (W->Y[i] > ymax) ymax = W->Y[i]; }
    size_t R = (size_t)(ymax - ymin) + 2;
    if (R > W->ncnt) { W->ncnt = R * 2; W->cnt = realloc(W->cnt, W->ncnt * sizeof(int)); }
    memset(W->cnt, 0, R * sizeof(int));
    for (int i = 0; i < n; i++) W->cnt[W->Y[i] - ymin + 1]++;
    for (size_t r = 1; r < R; r++) W->cnt[r] += W->cnt[r - 1];
    for (int i = 0; i < n; i++) W->ord[W->cnt[W->Y[i] - ymin]++] = i;   /* grouped by y, rows in order */
    /* within each row, by x (insertion sort: rows are short) */
    for (int a = 0; a < n; ) {
        int b = a, y = W->Y[W->ord[a]];
        while (b < n && W->Y[W->ord[b]] == y) b++;
        for (int i = a + 1; i < b; i++) {
            int e = W->ord[i], xe = W->X[e], j = i - 1;
            while (j >= a && W->X[W->ord[j]] > xe) { W->ord[j + 1] = W->ord[j]; j--; }
            W->ord[j + 1] = e;
        }
        a = b;
    }
}
int w_step(void *p, int frames) {
    world *W = p;
    for (int t = 0; t < frames; t++) {
        order(W);
        for (int oi = 0; oi < W->n; oi++) {
            int i = W->ord[oi], d = W->D[i];
            int pref = W->K[i] == 0 ? LEFTOF[d] : RIGHTOF[d], other = W->K[i] == 0 ? RIGHTOF[d] : LEFTOF[d];
            int tries[2] = {pref, d}, moved = 0;
            for (int q = 0; q < 2 && !moved; q++) {
                int nd = tries[q], qx = W->X[i] + SX[nd], qy = W->Y[i] + SY[nd];
                if (!tget(W, qx, qy)) { tdel(W, W->X[i], W->Y[i]); W->X[i] = qx; W->Y[i] = qy; W->D[i] = nd; tput(W, qx, qy, i + 1); moved = 1; }
            }
            if (!moved) W->D[i] = other;
        }
    }
    return 0;
}
int w_dump(void *p, int *out) {
    world *W = p;
    for (int i = 0; i < W->n; i++) { out[4 * i] = W->X[i]; out[4 * i + 1] = W->Y[i]; out[4 * i + 2] = W->K[i]; out[4 * i + 3] = W->D[i]; }
    return W->n;
}

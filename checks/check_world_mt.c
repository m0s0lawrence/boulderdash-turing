/* checks/check_world_mt.c -- the threaded engine (src/world_mt.c) against the single-thread one (src/world.c).
 * Random caves at random places (across block and page edges), 1 to 10 threads, stepped in random chunks;
 * reads (wm_probe) at random frames and places, some on gliders exactly, some changed, some on empty ground,
 * checked against the single-thread engine frame by frame; and the flies saved and reloaded between chunks,
 * as a checkpoint does.
 *   make check-mt        (or: cc -O2 -o check_world_mt checks/check_world_mt.c src/world.c src/world_mt.c -lpthread)
 *   ./check_world_mt 1500
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
void *w_new(void); int w_add_walls(void*, int, const int*); int w_add_fly(void*, int,int,int,int); int w_step(void*, int); int w_dump(void*, int*); void w_free(void*); int w_get(void*, int, int); int w_count(void*);
void *wm_new(int); int wm_add_walls(void*, int, const int*); int wm_add_fly(void*, int,int,int,int); int wm_step(void*, int); int wm_dump(void*, int*); void wm_free(void*);
void wm_set_time(void*, int); int wm_probe(void*, int, int, const int*, const int*, int); int wm_probe_results(void*, int*, int*, int); void wm_rehome(void*);
void wm_clear_flies(void*); int wm_count(void*);
static int cmp(const void *a, const void *b) { const int *p = a, *q = b; for (int i = 0; i < 4; i++) if (p[i] != q[i]) return p[i] < q[i] ? -1 : 1; return 0; }
typedef struct { int t, n, xy[8], code[4], exp; } pr;
int main(int argc, char **argv) {
    int seeds = atoi(argv[1]), bad = 0, tot = 0, ones = 0, zeros = 0, negs = 0;
    for (int s = 1; s <= seeds; s++) {
        srand(1000 + s);
        int W = 10 + rand() % 120, H = 10 + rand() % 300, ox = rand() % 10000 - 5000, oy = rand() % 10000 - 5000;
        int nth = 1 + rand() % 10; double pw = (rand() % 30) / 100.0, pf = (rand() % 40) / 100.0;
        int *wl = malloc(8 * (W + 2) * (H + 2) + 64), nw = 0, *fl = malloc(16 * W * H + 16), nf = 0;
        for (int y = -1; y <= H; y++) for (int x = -1; x <= W; x++) {
            int edge = x < 0 || y < 0 || x == W || y == H;
            if (edge || rand() < pw * RAND_MAX) { wl[2*nw] = x + ox; wl[2*nw+1] = y + oy; nw++; }
            else if (rand() < pf * RAND_MAX) { fl[4*nf] = x+ox; fl[4*nf+1] = y+oy; fl[4*nf+2] = rand() % 2; fl[4*nf+3] = 1 + rand() % 4; nf++; }
        }
        void *A = w_new(); w_add_walls(A, nw, wl); for (int i = 0; i < nf; i++) w_add_fly(A, fl[4*i], fl[4*i+1], fl[4*i+2], fl[4*i+3]);
        int T = 300, T0 = 1000; pr *P = malloc(sizeof(pr) * 4 * T); int np = 0;
        int *d = malloc(16 * W * H + 16);
        for (int t = 1; t <= T; t++) {
            w_step(A, 1);
            int m = w_dump(A, d);
            for (int q = 0; q < 3 && m; q++) {        /* reads at this frame */
                pr *R = &P[np]; R->t = T0 + t;
                int i = rand() % m, x = d[4*i], y = d[4*i+1], kind = rand() % 4;
                if (kind == 3) { x = ox + rand() % W; y = oy + rand() % H; }
                R->n = 0;
                for (int dy = 0; dy < 3 && R->n < 4; dy++) for (int dx = -1; dx < 3 && R->n < 4; dx++) {
                    int v = w_get(A, x + dx, y + dy);
                    if (v > 0 || (kind >= 2 && v == 0 && rand() % 3 == 0)) { R->xy[2*R->n] = x+dx; R->xy[2*R->n+1] = y+dy; R->code[R->n] = v > 0 ? v : 1 + rand() % 10; R->n++; }
                }
                if (!R->n) continue;
                if (kind == 1) R->code[rand() % R->n] = 1 + rand() % 10;
                int all = 1, none = 1; for (int j = 0; j < R->n; j++) { int v = w_get(A, R->xy[2*j], R->xy[2*j+1]); if (v != R->code[j]) all = 0; if (v > 0) none = 0; }
                R->exp = all ? 1 : none ? 0 : -1; np++;
            }
        }
        void *B = wm_new(nth); wm_add_walls(B, nw, wl); for (int i = 0; i < nf; i++) wm_add_fly(B, fl[4*i], fl[4*i+1], fl[4*i+2], fl[4*i+3]);
        wm_set_time(B, T0); if (rand() % 2) wm_rehome(B);
        for (int i = 0; i < np; i++) if (wm_probe(B, P[i].t, P[i].n, P[i].xy, P[i].code, i)) { printf("probe refused\n"); return 1; }
        int *got = malloc(sizeof(int) * np), *ids = malloc(sizeof(int) * np), *res = malloc(sizeof(int) * np); for (int i = 0; i < np; i++) got[i] = -9;
        int done = 0, ck = rand() % 2;
        while (done < T) {
            int n = 1 + rand() % 60; if (done + n > T) n = T - done;
            if (wm_step(B, n)) { printf("step refused\n"); return 1; }
            done += n;
            int m = wm_probe_results(B, ids, res, np); for (int i = 0; i < m; i++) got[ids[i]] = res[i];
            if (ck && done < T) {            /* save and reload the flies, as a checkpoint would */
                int c = wm_count(B), *dd = malloc(16 * (size_t)c + 16); int mm = wm_dump(B, dd);
                wm_clear_flies(B); if (wm_count(B)) { printf("clear failed\n"); return 1; }
                for (int i = 0; i < mm; i++) wm_add_fly(B, dd[4*i], dd[4*i+1], dd[4*i+2], dd[4*i+3]); free(dd);
            }
        }
        int sb = 0; for (int i = 0; i < np; i++) { tot++; if (P[i].exp == 1) ones++; else if (P[i].exp == 0) zeros++; else negs++; if (got[i] != P[i].exp) sb++; }
        int na = w_dump(A, d), *db = malloc(16 * W * H + 16), nb = wm_dump(B, db); qsort(d, na, 16, cmp); qsort(db, nb, 16, cmp);
        if (na != nb || memcmp(d, db, 16 * (size_t)na)) { printf("seed %d: final caves differ\n", s); sb++; }
        if (sb) { printf("seed %d (%d threads): %d wrong\n", s, nth, sb); bad++; }
        w_free(A); wm_free(B); free(wl); free(fl); free(P); free(d); free(db); free(got); free(ids); free(res);
    }
    printf("%d caves, %d reads (%d present, %d empty, %d other), %d caves with differences\n", seeds, tot, ones, zeros, negs, bad);
    return bad != 0;
}

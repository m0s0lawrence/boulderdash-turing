/* bdsim -- run a cave of fireflies, butterflies and brick wall for some frames.
 *
 *   bdsim FRAMES < cave.txt > later.txt
 *
 * Cave format: an optional first line "@ X Y" gives the coordinates of the top-left character (default 0 0);
 * then one line per row.  Characters:
 *   .  empty            #  brick wall
 *   L U R D             firefly facing left / up / right / down
 *   l u r d             butterfly facing left / up / right / down
 * Anything else counts as empty.  The output is in the same format, cropped to the occupied area.
 * Copyright (c) 2026 Soroush Hajizadeh and Michael S. Lawrence.  MIT license. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include "flies.h"

int main(int argc, char **argv) {
    if (argc < 2) { fprintf(stderr, "usage: bdsim FRAMES < cave.txt\n"); return 2; }
    long frames = atol(argv[1]);
    int cap = 1024, n = 0, wcap = 1024, nw = 0, x0 = 0, y0 = 0, row = 0;
    int *f = malloc(cap * 4 * sizeof(int)), *w = malloc(wcap * 2 * sizeof(int));
    static char line[1 << 20];
    while (fgets(line, sizeof line, stdin)) {
        if (line[0] == '@') { sscanf(line + 1, "%d %d", &x0, &y0); continue; }
        for (int col = 0; line[col] && line[col] != '\n' && line[col] != '\r'; col++) {
            char ch = line[col]; int x = x0 + col, y = y0 + row;
            if (ch == '#') { if (nw == wcap) { wcap *= 2; w = realloc(w, wcap * 2 * sizeof(int)); } w[2 * nw] = x; w[2 * nw + 1] = y; nw++; continue; }
            const char *dirs = "LURD"; const char *p = strchr(dirs, toupper((unsigned char)ch));
            if (!p || !*p) continue;
            if (n == cap) { cap *= 2; f = realloc(f, cap * 4 * sizeof(int)); }
            f[4 * n] = x; f[4 * n + 1] = y; f[4 * n + 2] = isupper((unsigned char)ch) ? 0 : 1; f[4 * n + 3] = (int)(p - dirs) + 1; n++;
        }
        row++;
    }
    if (bd_simulate(n, f, nw, w, (int)frames) != 0) { fprintf(stderr, "bdsim: bad cave\n"); return 1; }
    if (n + nw == 0) return 0;
    int mnx = 1 << 30, mny = 1 << 30, mxx = -(1 << 30), mxy = -(1 << 30);
    for (int i = 0; i < n; i++) { if (f[4*i] < mnx) mnx = f[4*i]; if (f[4*i] > mxx) mxx = f[4*i]; if (f[4*i+1] < mny) mny = f[4*i+1]; if (f[4*i+1] > mxy) mxy = f[4*i+1]; }
    for (int i = 0; i < nw; i++) { if (w[2*i] < mnx) mnx = w[2*i]; if (w[2*i] > mxx) mxx = w[2*i]; if (w[2*i+1] < mny) mny = w[2*i+1]; if (w[2*i+1] > mxy) mxy = w[2*i+1]; }
    long W = mxx - mnx + 1, H = mxy - mny + 1;
    if (W * H > 200000000L) { fprintf(stderr, "bdsim: result too large to print (%ld x %ld)\n", W, H); return 1; }
    char *g = malloc(W * H); memset(g, '.', W * H);
    for (int i = 0; i < nw; i++) g[(w[2*i+1] - mny) * W + (w[2*i] - mnx)] = '#';
    for (int i = 0; i < n; i++) { char c = "?LURD"[f[4*i+3]]; g[(f[4*i+1] - mny) * W + (f[4*i] - mnx)] = f[4*i+2] ? (char)tolower(c) : c; }
    printf("@ %d %d\n", mnx, mny);
    for (long r = 0; r < H; r++) { fwrite(g + r * W, 1, W, stdout); putchar('\n'); }
    return 0;
}

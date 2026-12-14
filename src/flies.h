/* Run `frames` frames of the Boulder Dash fly rules.
 *   f:  n flies, 4 ints each: x, y, kind (0 firefly, 1 butterfly), direction (1 left, 2 up, 3 right, 4 down);
 *       updated in place.  x grows to the right, y grows downward.
 *   w:  nw wall squares, 2 ints each: x, y.
 * Returns 0, or a negative number on error (out of memory, or two things on one square). */
int bd_simulate(int n, int *f, int nw, const int *w, int frames);

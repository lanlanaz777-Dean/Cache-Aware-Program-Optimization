#define _POSIX_C_SOURCE 200112L
#include <limits.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "defs.h"

void naive_rotate(int, pixel *, pixel *);
void naive_smooth(int, pixel *, pixel *);
void add_rotate_function(lab_test_func f, char *s) { (void)f; (void)s; }
void add_smooth_function(lab_test_func f, char *s) { (void)f; (void)s; }

int main(int argc, char **argv)
{
    if (argc != 5) return 2;
    lab_test_func kernel;
    if (!strcmp(argv[1], "naive_rotate")) kernel = naive_rotate;
    else if (!strcmp(argv[1], "rotate")) kernel = rotate;
    else if (!strcmp(argv[1], "naive_smooth")) kernel = naive_smooth;
    else if (!strcmp(argv[1], "smooth")) kernel = smooth;
    else return 2;
    int dim = atoi(argv[2]), reps = atoi(argv[4]);
    if (dim < 1 || dim > 4096 || reps < 1) return 2;
    size_t count = (size_t)dim * dim;
    void *a = NULL, *b = NULL;
    if (posix_memalign(&a, 64, count * sizeof(pixel)) ||
        posix_memalign(&b, 64, count * sizeof(pixel))) {
        free(a); free(b); return 2;
    }
    pixel *src = a, *dst = b;
    uint32_t state = 113;
    for (size_t i = 0; i < count; ++i) {
        state = 1664525u * state + 1013904223u;
        src[i] = (pixel){state >> 16, state & 0xffffu, (state >> 8) & 0xffffu};
    }
    if (!strcmp(argv[3], "time")) {
        struct timespec start, end;
        for (int i = 0; i < 2; ++i) kernel(dim, src, dst);
        if (clock_gettime(CLOCK_MONOTONIC_RAW, &start)) return 2;
        for (int i = 0; i < reps; ++i) kernel(dim, src, dst);
        if (clock_gettime(CLOCK_MONOTONIC_RAW, &end)) return 2;
        double ms = (end.tv_sec-start.tv_sec)*1000.0 + (end.tv_nsec-start.tv_nsec)/1e6;
        printf("%.9f\n", ms/reps);
    } else if (!strcmp(argv[3], "profile") || !strcmp(argv[3], "dump")) {
        kernel(dim, src, dst);
        if (!strcmp(argv[3], "dump") && fwrite(dst, sizeof(pixel), count, stdout) != count)
            return 2;
    } else return 2;
    free(b); free(a);
    return 0;
}

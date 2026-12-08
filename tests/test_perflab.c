#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "defs.h"

/* kernels.c has a registry for the course driver; this test calls the entries directly. */
void add_rotate_function(lab_test_func f, char *name) { (void)f; (void)name; }
void add_smooth_function(lab_test_func f, char *name) { (void)f; (void)name; }

static pixel *allocate_image(size_t count)
{
    pixel *image = malloc(count * sizeof(*image));
    if (!image) {
        perror("malloc");
        exit(EXIT_FAILURE);
    }
    return image;
}

static int equal_pixel(pixel a, pixel b)
{
    return a.red == b.red && a.green == b.green && a.blue == b.blue;
}

/* Invert the destination coordinates of a 90-degree counterclockwise rotation. */
static pixel expected_rotate(int dim, int row, int col, const pixel *input)
{
    return input[col * dim + (dim - 1 - row)];
}

static pixel expected_smooth(int dim, int row, int col, const pixel *input)
{
    unsigned int red = 0, green = 0, blue = 0, count = 0;
    for (int dy = -1; dy <= 1; ++dy) {
        for (int dx = -1; dx <= 1; ++dx) {
            int y = row + dy, x = col + dx;
            if (y < 0 || y >= dim || x < 0 || x >= dim)
                continue;
            pixel p = input[y * dim + x];
            red += p.red;
            green += p.green;
            blue += p.blue;
            ++count;
        }
    }
    return (pixel){red / count, green / count, blue / count};
}

typedef pixel (*reference_fn)(int, int, int, const pixel *);

static void check(const char *name, lab_test_func kernel, reference_fn reference,
                  int dim, const pixel *input, const char *pattern)
{
    size_t count = (size_t)dim * dim;
    pixel *src = allocate_image(count);
    pixel *dst = allocate_image(count);
    pixel *expected = allocate_image(count);
    memcpy(src, input, count * sizeof(*src));

    for (int row = 0; row < dim; ++row) {
        for (int col = 0; col < dim; ++col) {
            int i = row * dim + col;
            expected[i] = reference(dim, row, col, input);
            /* An omitted store must fail, including at the last row and column. */
            dst[i] = expected[i];
            dst[i].red ^= 0xffffu;
        }
    }

    kernel(dim, src, dst);
    for (size_t i = 0; i < count; ++i) {
        if (!equal_pixel(src[i], input[i])) {
            fprintf(stderr, "%s dim=%d %s: source changed at (%zu,%zu)\n",
                    name, dim, pattern, i / dim, i % dim);
            exit(EXIT_FAILURE);
        }
        if (!equal_pixel(dst[i], expected[i])) {
            pixel got = dst[i], want = expected[i];
            fprintf(stderr, "%s dim=%d %s at (%zu,%zu): got (%u,%u,%u), expected (%u,%u,%u)\n",
                    name, dim, pattern, i / dim, i % dim,
                    (unsigned)got.red, (unsigned)got.green, (unsigned)got.blue,
                    (unsigned)want.red, (unsigned)want.green, (unsigned)want.blue);
            exit(EXIT_FAILURE);
        }
    }
    free(expected);
    free(dst);
    free(src);
}

static unsigned short next_channel(uint32_t *state)
{
    *state = 1664525u * *state + 1013904223u;
    return (unsigned short)(*state >> 16);
}

int main(void)
{
    const int dims[] = {1, 2, 3, 4, 15, 16, 17, 31, 32, 33, 63, 64, 96, 128, 256, 512, 544, 1024};
    for (size_t d = 0; d < sizeof(dims) / sizeof(dims[0]); ++d) {
        int dim = dims[d];
        size_t count = (size_t)dim * dim;
        pixel *input = allocate_image(count);
        uint32_t state = 113u;
        for (int pattern = 0; pattern < 2; ++pattern) {
            for (size_t i = 0; i < count; ++i) {
                if (pattern == 0) {
                    input[i].red = next_channel(&state);
                    input[i].green = next_channel(&state);
                    input[i].blue = next_channel(&state);
                } else {
                    input[i] = (pixel){65535, 65535, 65535};
                }
            }
            const char *label = pattern == 0 ? "mixed-RGB" : "max-RGB";
            check("rotate", rotate, expected_rotate, dim, input, label);
            check("smooth", smooth, expected_smooth, dim, input, label);
        }
        free(input);
        printf("  PASS rotate and smooth: %dx%d, mixed and maximum RGB\n", dim, dim);
    }
    return 0;
}

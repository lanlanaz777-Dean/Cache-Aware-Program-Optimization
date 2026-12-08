/* Four exact unsigned 32-bit sums per vector; GCC on x86 with SSE2. */
#include <stddef.h>
#include <stdint.h>
#include <string.h>

typedef uint16_t four_samples __attribute__((vector_size(8)));
typedef uint32_t four_sums __attribute__((vector_size(16)));
_Static_assert(sizeof(pixel) == 6 && offsetof(pixel, green) == 2 &&
               offsetof(pixel, blue) == 4, "Expected packed RGB16 pixels.");

static inline four_sums read_four(const unsigned char *bytes)
{
    four_samples input;
    memcpy(&input, bytes, sizeof(input));
    return __builtin_convertvector(input, four_sums);
}

static inline four_sums horizontal_four(const unsigned char *center)
{
    return read_four(center - sizeof(pixel)) + read_four(center)
         + read_four(center + sizeof(pixel));
}

void smooth(int dim, pixel *src, pixel *dst)
{
    if (dim < 3) {
        naive_smooth(dim, src, dst);
        return;
    }
    const unsigned char *input = (const unsigned char *)src;
    unsigned char *output = (unsigned char *)dst;
    size_t stride = (size_t)dim * sizeof(pixel);

    for (int col = 0; col < dim; ++col)
        dst[col] = avg(dim, 0, col, src);
    for (int row = 1; row < dim - 1; ++row) {
        size_t row_start = row * stride;
        dst[RIDX(row, 0, dim)] = avg(dim, row, 0, src);
        int col = 1;
        for (; col + 3 < dim - 1; col += 4) {
            /* Four RGB pixels have twelve channels: three groups of four. */
            for (int group = 0; group < 3; ++group) {
                size_t offset = row_start + col * sizeof(pixel) + group * sizeof(four_samples);
                const unsigned char *center = input + offset;
                four_sums sum = horizontal_four(center - stride)
                              + horizontal_four(center)
                              + horizontal_four(center + stride);
                four_samples result = __builtin_convertvector(sum / 9u, four_samples);
                memcpy(output + offset, &result, sizeof(result));
            }
        }
        for (; col < dim; ++col)
            dst[RIDX(row, col, dim)] = avg(dim, row, col, src);
    }
    int last = dim - 1;
    for (int col = 0; col < dim; ++col)
        dst[RIDX(last, col, dim)] = avg(dim, last, col, src);
}

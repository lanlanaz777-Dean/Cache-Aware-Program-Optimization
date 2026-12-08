#include "defs.h"

/* Process input tiles in row order; each inner loop writes a row of dst. */
void rotate_block16(int dim, pixel *src, pixel *dst)
{
    enum { block_size = 16 };

    for (int row_start = 0; row_start < dim; row_start += block_size) {
        int row_end = row_start + block_size;
        if (row_end > dim)
            row_end = dim;

        for (int col_start = 0; col_start < dim; col_start += block_size) {
            int col_end = col_start + block_size;
            if (col_end > dim)
                col_end = dim;

            for (int col = col_start; col < col_end; ++col) {
                for (int row = row_start; row < row_end; ++row) {
                    dst[RIDX(dim - 1 - col, row, dim)] = src[RIDX(row, col, dim)];
                }
            }
        }
    }
}

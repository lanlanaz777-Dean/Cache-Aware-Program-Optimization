/* Alternative smooth() for insertion after the original avg() in kernels.c. */
typedef struct {
    unsigned red, green, blue;
} column_sum;

static inline column_sum sum_column(const pixel *top, const pixel *mid,
                                    const pixel *bottom)
{
    return (column_sum){
        top->red + mid->red + bottom->red,
        top->green + mid->green + bottom->green,
        top->blue + mid->blue + bottom->blue
    };
}

void smooth(int dim, pixel *src, pixel *dst)
{
    if (dim < 3) {
        naive_smooth(dim, src, dst);
        return;
    }

    for (int col = 0; col < dim; ++col)
        dst[col] = avg(dim, 0, col, src);

    for (int row = 1; row < dim - 1; ++row) {
        const pixel *mid = &src[RIDX(row, 0, dim)];
        const pixel *top = mid - dim;
        const pixel *bottom = mid + dim;
        pixel *out = &dst[RIDX(row, 0, dim)];
        out[0] = avg(dim, row, 0, src);
        column_sum left = sum_column(top, mid, bottom);
        column_sum center = sum_column(top + 1, mid + 1, bottom + 1);
        for (int col = 1; col < dim - 1; ++col) {
            int next = col + 1;
            column_sum right = sum_column(top + next, mid + next, bottom + next);
            out[col].red = (left.red + center.red + right.red) / 9;
            out[col].green = (left.green + center.green + right.green) / 9;
            out[col].blue = (left.blue + center.blue + right.blue) / 9;
            left = center;
            center = right;
        }
        out[dim - 1] = avg(dim, row, dim - 1, src);
    }

    int last = dim - 1;
    for (int col = 0; col < dim; ++col)
        dst[RIDX(last, col, dim)] = avg(dim, last, col, src);
}

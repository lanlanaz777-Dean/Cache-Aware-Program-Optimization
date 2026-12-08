/* Alternative smooth() for insertion after avg() in kernels.c. */
typedef struct {
    unsigned red, green, blue;
} rgb_sum;

typedef struct {
    rgb_sum upper, lower;
} column_pair;

static inline column_pair paired_column(const pixel *a, const pixel *b,
                                        const pixel *c, const pixel *d)
{
    rgb_sum middle = {b->red + c->red, b->green + c->green, b->blue + c->blue};
    return (column_pair){
        {middle.red + a->red, middle.green + a->green, middle.blue + a->blue},
        {middle.red + d->red, middle.green + d->green, middle.blue + d->blue}
    };
}

static inline pixel average_columns(rgb_sum left, rgb_sum center, rgb_sum right)
{
    return (pixel){(left.red + center.red + right.red) / 9,
                   (left.green + center.green + right.green) / 9,
                   (left.blue + center.blue + right.blue) / 9};
}

void smooth(int dim, pixel *src, pixel *dst)
{
    if (dim < 3) {
        naive_smooth(dim, src, dst);
        return;
    }
    for (int col = 0; col < dim; ++col)
        dst[col] = avg(dim, 0, col, src);

    int row = 1;
    for (; row + 1 < dim - 1; row += 2) {
        const pixel *a = &src[RIDX(row - 1, 0, dim)];
        const pixel *b = a + dim, *c = b + dim, *d = c + dim;
        pixel *upper = &dst[RIDX(row, 0, dim)];
        pixel *lower = upper + dim;
        upper[0] = avg(dim, row, 0, src);
        lower[0] = avg(dim, row + 1, 0, src);
        column_pair left = paired_column(a, b, c, d);
        column_pair center = paired_column(a + 1, b + 1, c + 1, d + 1);
        for (int col = 1; col < dim - 1; ++col) {
            int next = col + 1;
            column_pair right = paired_column(a + next, b + next, c + next, d + next);
            upper[col] = average_columns(left.upper, center.upper, right.upper);
            lower[col] = average_columns(left.lower, center.lower, right.lower);
            left = center;
            center = right;
        }
        upper[dim - 1] = avg(dim, row, dim - 1, src);
        lower[dim - 1] = avg(dim, row + 1, dim - 1, src);
    }
    /* The last border row and any unpaired interior row. */
    for (; row < dim; ++row)
        for (int col = 0; col < dim; ++col)
            dst[RIDX(row, col, dim)] = avg(dim, row, col, src);
}

/* Compile separately with DER_SOURCE pointing to the baseline or submitted C file. */
#include <stdlib.h>
#include <time.h>
#define main deriche_course_main
#include DER_SOURCE
#undef main

int main(int argc, char **argv)
{
    if (argc != 2) return 2;
    int reps = atoi(argv[1]);
    if (reps < 0) return 2;
    int w = W, h = H;
    DATA_TYPE alpha;
    POLYBENCH_2D_ARRAY_DECL(imgIn, DATA_TYPE, W, H, w, h);
    POLYBENCH_2D_ARRAY_DECL(imgOut, DATA_TYPE, W, H, w, h);
    POLYBENCH_2D_ARRAY_DECL(y1, DATA_TYPE, W, H, w, h);
#ifdef ORIGINAL_DERICHE
    POLYBENCH_2D_ARRAY_DECL(y2, DATA_TYPE, W, H, w, h);
    #define CALL_KERNEL() kernel_deriche(w,h,alpha,POLYBENCH_ARRAY(imgIn), \
        POLYBENCH_ARRAY(imgOut),POLYBENCH_ARRAY(y1),POLYBENCH_ARRAY(y2))
#else
    #define CALL_KERNEL() kernel_deriche(w,h,alpha,POLYBENCH_ARRAY(imgIn), \
        POLYBENCH_ARRAY(imgOut),POLYBENCH_ARRAY(y1))
#endif
    init_array(w,h,&alpha,POLYBENCH_ARRAY(imgIn),POLYBENCH_ARRAY(imgOut));
    if (reps == 0) {
        CALL_KERNEL();
        for (int i = 0; i < w; ++i)
            if (fwrite((POLYBENCH_ARRAY(imgOut))[i], sizeof(DATA_TYPE), h, stdout) != (size_t)h)
                return 2;
    } else {
        struct timespec start, end;
        for (int i = 0; i < 3; ++i) {
            __asm__ volatile ("" ::: "memory");
            CALL_KERNEL();
        }
        __asm__ volatile ("" ::: "memory");
        if (clock_gettime(CLOCK_MONOTONIC_RAW, &start)) return 2;
        for (int i = 0; i < reps; ++i) {
            __asm__ volatile ("" ::: "memory");
            CALL_KERNEL();
        }
        __asm__ volatile ("" ::: "memory");
        if (clock_gettime(CLOCK_MONOTONIC_RAW, &end)) return 2;
        double ms=(end.tv_sec-start.tv_sec)*1000.0 + (end.tv_nsec-start.tv_nsec)/1e6;
        printf("%.9f\n",ms/reps);
    }
    POLYBENCH_FREE_ARRAY(imgIn);
    POLYBENCH_FREE_ARRAY(imgOut);
    POLYBENCH_FREE_ARRAY(y1);
#ifdef ORIGINAL_DERICHE
    POLYBENCH_FREE_ARRAY(y2);
#endif
    return 0;
}

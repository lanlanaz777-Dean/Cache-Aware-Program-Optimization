/**
 * This version is stamped on May 10, 2016
 *
 * Contact:
 *   Louis-Noel Pouchet <pouchet.ohio-state.edu>
 *   Tomofumi Yuki <tomofumi.yuki.fr>
 *
 * Web address: http://polybench.sourceforge.net
 */
/* deriche.c: this file is part of PolyBench/C */

#include <stdio.h>
#include <unistd.h>
#include <string.h>
#include <math.h>

/* Include polybench common header. */
#include <polybench.h>

/* Include benchmark-specific header. */
#include "deriche.h"


/* Array initialization. */
static
void init_array (int w, int h, DATA_TYPE* alpha,
		 DATA_TYPE POLYBENCH_2D(imgIn,W,H,w,h),
		 DATA_TYPE POLYBENCH_2D(imgOut,W,H,w,h))
{
  int i, j;

  *alpha=0.25; //parameter of the filter

  //input should be between 0 and 1 (grayscale image pixel)
  for (i = 0; i < w; i++)
     for (j = 0; j < h; j++)
	imgIn[i][j] = (DATA_TYPE) ((313*i+991*j)%65536) / 65535.0f;
}


/* DCE code. Must scan the entire live-out data.
   Can be used also to check the correctness of the output. */
static
void print_array(int w, int h,
		 DATA_TYPE POLYBENCH_2D(imgOut,W,H,w,h))

{
  int i, j;

  POLYBENCH_DUMP_START;
  POLYBENCH_DUMP_BEGIN("imgOut");
  for (i = 0; i < w; i++)
    for (j = 0; j < h; j++) {
      if ((i * h + j) % 20 == 0) fprintf(POLYBENCH_DUMP_TARGET, "\n");
      fprintf(POLYBENCH_DUMP_TARGET, DATA_PRINTF_MODIFIER, imgOut[i][j]);
    }
  POLYBENCH_DUMP_END("imgOut");
  POLYBENCH_DUMP_FINISH;
}



/* Main computational kernel. The whole function will be timed,
   including the call and return. */
/* Original code provided by Gael Deest */
static
void kernel_deriche(int w, int h, DATA_TYPE alpha,
       DATA_TYPE POLYBENCH_2D(imgIn, W, H, w, h),
       DATA_TYPE POLYBENCH_2D(imgOut, W, H, w, h),
       DATA_TYPE POLYBENCH_2D(y1, W, H, w, h)) {

    DATA_TYPE k;
    DATA_TYPE a1, a2, a3, a4, a5, a6, a7, a8;
    DATA_TYPE b1, b2, c1, c2;

#pragma scop
   k = (SCALAR_VAL(1.0)-EXP_FUN(-alpha))*(SCALAR_VAL(1.0)-EXP_FUN(-alpha))/(SCALAR_VAL(1.0)+SCALAR_VAL(2.0)*alpha*EXP_FUN(-alpha)-EXP_FUN(SCALAR_VAL(2.0)*alpha));
   a1 = a5 = k;
   a2 = a6 = k*EXP_FUN(-alpha)*(alpha-SCALAR_VAL(1.0));
   a3 = a7 = k*EXP_FUN(-alpha)*(alpha+SCALAR_VAL(1.0));
   a4 = a8 = -k*EXP_FUN(SCALAR_VAL(-2.0)*alpha);
   b1 =  POW_FUN(SCALAR_VAL(2.0),-alpha);
   b2 = -EXP_FUN(SCALAR_VAL(-2.0)*alpha);
   c1 = c2 = 1;

    enum { ROWS = 16 };
    int first_row = 0;
    for (; first_row + ROWS <= _PB_W; first_row += ROWS) {
        DATA_TYPE inputs[H][ROWS], forward_values[H][ROWS];
        for (int lane = 0; lane < ROWS; ++lane)
            for (int col = 0; col < _PB_H; ++col)
                inputs[col][lane] = imgIn[first_row + lane][col];
        DATA_TYPE prev_in[ROWS] = {0}, prev_y[ROWS] = {0}, prev2_y[ROWS] = {0};
        for (int col = 0; col < _PB_H; ++col) {
            for (int lane = 0; lane < ROWS; ++lane) {
                DATA_TYPE input = inputs[col][lane];
                DATA_TYPE forward = a1*input + a2*prev_in[lane] + b1*prev_y[lane] + b2*prev2_y[lane];
                forward_values[col][lane] = forward;
                prev_in[lane] = input;
                prev2_y[lane] = prev_y[lane];
                prev_y[lane] = forward;
            }
        }
        DATA_TYPE next_in[ROWS] = {0}, next2_in[ROWS] = {0};
        DATA_TYPE next_y[ROWS] = {0}, next2_y[ROWS] = {0};
        for (int col = _PB_H - 1; col >= 0; --col) {
            for (int lane = 0; lane < ROWS; ++lane) {
                DATA_TYPE reverse = a3*next_in[lane] + a4*next2_in[lane] + b1*next_y[lane] + b2*next2_y[lane];
                next2_in[lane] = next_in[lane];
                next_in[lane] = inputs[col][lane];
                next2_y[lane] = next_y[lane];
                next_y[lane] = reverse;
                forward_values[col][lane] = c1 * (forward_values[col][lane] + reverse);
            }
        }
        for (int lane = 0; lane < ROWS; ++lane)
            for (int col = 0; col < _PB_H; ++col)
                imgOut[first_row + lane][col] = forward_values[col][lane];
    }
    for (int row = first_row; row < _PB_W; ++row) {
        DATA_TYPE prev_in = 0, prev_y = 0, prev2_y = 0;
        for (int col = 0; col < _PB_H; ++col) {
            DATA_TYPE input = imgIn[row][col];
            DATA_TYPE forward = a1*input + a2*prev_in + b1*prev_y + b2*prev2_y;
            imgOut[row][col] = forward;
            prev_in = input;
            prev2_y = prev_y;
            prev_y = forward;
        }
        DATA_TYPE next_in = 0, next2_in = 0, next_y = 0, next2_y = 0;
        for (int col = _PB_H - 1; col >= 0; --col) {
            DATA_TYPE reverse = a3*next_in + a4*next2_in + b1*next_y + b2*next2_y;
            next2_in = next_in;
            next_in = imgIn[row][col];
            next2_y = next_y;
            next_y = reverse;
            imgOut[row][col] = c1 * (imgOut[row][col] + reverse);
        }
    }

    enum { COLS = 32 };
    int first = 0;
    for (; first + COLS <= _PB_H; first += COLS) {
        DATA_TYPE prev_in[COLS] = {0}, prev_y[COLS] = {0}, prev2_y[COLS] = {0};
        for (int row = 0; row < _PB_W; ++row) {
            for (int lane = 0; lane < COLS; ++lane) {
                int col = first + lane;
                DATA_TYPE input = imgOut[row][col];
                DATA_TYPE forward = a5*input + a6*prev_in[lane] + b1*prev_y[lane] + b2*prev2_y[lane];
                y1[row][col] = forward;
                prev_in[lane] = input;
                prev2_y[lane] = prev_y[lane];
                prev_y[lane] = forward;
            }
        }
        DATA_TYPE next_in[COLS] = {0}, next2_in[COLS] = {0};
        DATA_TYPE next_y[COLS] = {0}, next2_y[COLS] = {0};
        for (int row = _PB_W - 1; row >= 0; --row) {
            for (int lane = 0; lane < COLS; ++lane) {
                int col = first + lane;
                DATA_TYPE input = imgOut[row][col];
                DATA_TYPE reverse = a7*next_in[lane] + a8*next2_in[lane] + b1*next_y[lane] + b2*next2_y[lane];
                next2_in[lane] = next_in[lane];
                next_in[lane] = input;
                next2_y[lane] = next_y[lane];
                next_y[lane] = reverse;
                imgOut[row][col] = c2 * (y1[row][col] + reverse);
            }
        }
    }
    for (; first < _PB_H; ++first) {
        DATA_TYPE prev_in = 0, prev_y = 0, prev2_y = 0;
        for (int row = 0; row < _PB_W; ++row) {
            DATA_TYPE input = imgOut[row][first];
            DATA_TYPE forward = a5*input + a6*prev_in + b1*prev_y + b2*prev2_y;
            y1[row][first] = forward;
            prev_in = input;
            prev2_y = prev_y;
            prev_y = forward;
        }
        DATA_TYPE next_in = 0, next2_in = 0;
        DATA_TYPE next_y = 0, next2_y = 0;
        for (int row = _PB_W - 1; row >= 0; --row) {
            DATA_TYPE input = imgOut[row][first];
            DATA_TYPE reverse = a7*next_in + a8*next2_in + b1*next_y + b2*next2_y;
            next2_in = next_in;
            next_in = input;
            next2_y = next_y;
            next_y = reverse;
            imgOut[row][first] = c2 * (y1[row][first] + reverse);
        }
    }

#pragma endscop
}


/*

static
void kernel_deriche(int w, int h, DATA_TYPE alpha,
       DATA_TYPE POLYBENCH_2D(imgIn, W, H, w, h),
       DATA_TYPE POLYBENCH_2D(imgOut, W, H, w, h),
       DATA_TYPE POLYBENCH_2D(y1, W, H, w, h),
       DATA_TYPE POLYBENCH_2D(y2, W, H, w, h)) {
    int i,j;
    DATA_TYPE xm1, tm1, ym1, ym2;
    DATA_TYPE xp1, xp2;
    DATA_TYPE tp1, tp2;
    DATA_TYPE yp1, yp2;

    DATA_TYPE k;
    DATA_TYPE a1, a2, a3, a4, a5, a6, a7, a8;
    DATA_TYPE b1, b2, c1, c2;

#pragma scop
   k = (SCALAR_VAL(1.0)-EXP_FUN(-alpha))*(SCALAR_VAL(1.0)-EXP_FUN(-alpha))/(SCALAR_VAL(1.0)+SCALAR_VAL(2.0)*alpha*EXP_FUN(-alpha)-EXP_FUN(SCALAR_VAL(2.0)*alpha));
   a1 = a5 = k;
   a2 = a6 = k*EXP_FUN(-alpha)*(alpha-SCALAR_VAL(1.0));
   a3 = a7 = k*EXP_FUN(-alpha)*(alpha+SCALAR_VAL(1.0));
   a4 = a8 = -k*EXP_FUN(SCALAR_VAL(-2.0)*alpha);
   b1 =  POW_FUN(SCALAR_VAL(2.0),-alpha);
   b2 = -EXP_FUN(SCALAR_VAL(-2.0)*alpha);
   c1 = c2 = 1;

   for (i=0; i<_PB_W; i++) {
        ym1 = SCALAR_VAL(0.0);
        ym2 = SCALAR_VAL(0.0);
        xm1 = SCALAR_VAL(0.0);
        for (j=0; j<_PB_H; j++) {
            y1[i][j] = a1*imgIn[i][j] + a2*xm1 + b1*ym1 + b2*ym2;
            xm1 = imgIn[i][j];
            ym2 = ym1;
            ym1 = y1[i][j];
        }
    }

    for (i=0; i<_PB_W; i++) {
        yp1 = SCALAR_VAL(0.0);
        yp2 = SCALAR_VAL(0.0);
        xp1 = SCALAR_VAL(0.0);
        xp2 = SCALAR_VAL(0.0);
        for (j=_PB_H-1; j>=0; j--) {
            y2[i][j] = a3*xp1 + a4*xp2 + b1*yp1 + b2*yp2;
            xp2 = xp1;
            xp1 = imgIn[i][j];
            yp2 = yp1;
            yp1 = y2[i][j];
        }
    }

    for (i=0; i<_PB_W; i++)
        for (j=0; j<_PB_H; j++) {
            imgOut[i][j] = c1 * (y1[i][j] + y2[i][j]);
        }

    for (j=0; j<_PB_H; j++) {
        tm1 = SCALAR_VAL(0.0);
        ym1 = SCALAR_VAL(0.0);
        ym2 = SCALAR_VAL(0.0);
        for (i=0; i<_PB_W; i++) {
            y1[i][j] = a5*imgOut[i][j] + a6*tm1 + b1*ym1 + b2*ym2;
            tm1 = imgOut[i][j];
            ym2 = ym1;
            ym1 = y1 [i][j];
        }
    }


    for (j=0; j<_PB_H; j++) {
        tp1 = SCALAR_VAL(0.0);
        tp2 = SCALAR_VAL(0.0);
        yp1 = SCALAR_VAL(0.0);
        yp2 = SCALAR_VAL(0.0);
        for (i=_PB_W-1; i>=0; i--) {
            y2[i][j] = a7*tp1 + a8*tp2 + b1*yp1 + b2*yp2;
            tp2 = tp1;
            tp1 = imgOut[i][j];
            yp2 = yp1;
            yp1 = y2[i][j];
        }
    }

    for (i=0; i<_PB_W; i++)
        for (j=0; j<_PB_H; j++)
            imgOut[i][j] = c2*(y1[i][j] + y2[i][j]);

#pragma endscop
}
*/

int main(int argc, char** argv)
{
#ifdef POLYBENCH_DUMP_ARRAYS
  if (!isatty(fileno(POLYBENCH_DUMP_TARGET))) {
    static char dump_buffer[32 * 1024];
    (void)setvbuf(POLYBENCH_DUMP_TARGET, dump_buffer, _IOFBF, sizeof dump_buffer);
  }
#endif

  /* Retrieve problem size. */
  int w = W;
  int h = H;

  /* Variable declaration/allocation. */
  DATA_TYPE alpha;
  POLYBENCH_2D_ARRAY_DECL(imgIn, DATA_TYPE, W, H, w, h);
  POLYBENCH_2D_ARRAY_DECL(imgOut, DATA_TYPE, W, H, w, h);
  POLYBENCH_2D_ARRAY_DECL(y1, DATA_TYPE, W, H, w, h);
  /* POLYBENCH_2D_ARRAY_DECL(y2, DATA_TYPE, W, H, w, h); */


  /* Initialize array(s). */
  init_array (w, h, &alpha, POLYBENCH_ARRAY(imgIn), POLYBENCH_ARRAY(imgOut));

  /* Start timer. */
  polybench_start_instruments;

  /* Run kernel. */
  /* kernel_deriche (w, h, alpha, POLYBENCH_ARRAY(imgIn), POLYBENCH_ARRAY(imgOut), POLYBENCH_ARRAY(y1), POLYBENCH_ARRAY(y2)); */
  kernel_deriche (w, h, alpha, POLYBENCH_ARRAY(imgIn), POLYBENCH_ARRAY(imgOut), POLYBENCH_ARRAY(y1));

  /* Stop and print timer. */
  polybench_stop_instruments;
  polybench_print_instruments;

  /* Prevent dead-code elimination. All live-out data must be printed
     by the function call in argument. */
  polybench_prevent_dce(print_array(w, h, POLYBENCH_ARRAY(imgOut)));

  /* Be clean. */
  POLYBENCH_FREE_ARRAY(imgIn);
  POLYBENCH_FREE_ARRAY(imgOut);
  POLYBENCH_FREE_ARRAY(y1);
  /* POLYBENCH_FREE_ARRAY(y2); */

  return 0;
}

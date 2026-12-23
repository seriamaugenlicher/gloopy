/* Cutting a line off at the edges of a rectangle. */
#include "bios.h"

/* Which sides of the rectangle a point is beyond: 1 left, 2 right, 4 top, 8 bottom. */
static u32 outside(s32 x, s32 y, u32 r) {
  return (x < (s16)W(r)       ? 1
          : x > (s16)W(r + 4) ? 2
                              : 0) |
         (y < (s16)W(r + 2)   ? 4
          : y > (s16)W(r + 6) ? 8
                              : 0);
}

/* a * b / divisor, with a 32-bit product of two signed halfwords. */
s32 multiply_divide(s32 a, s32 b, s32 divisor) {
  return ((s16)a * (s16)b) / (s16)divisor;
}

/* Clip the line to an inclusive rectangle {xmin, ymin, xmax, ymax}. Returns 0 when
   nothing is left. An end that is outside moves to the side it crosses first. */
u32 clip_line(u32 xp, u32 yp, u32 xq, u32 yq, u32 rect) {
  s32 x0 = (s16)W(xp), y0 = (s16)W(yp), x1 = (s16)W(xq), y1 = (s16)W(yq);
  for (;;) {
    u32 a = outside(x0, y0, rect), b = outside(x1, y1, rect);
    if (!(a | b)) {
      W(xp) = x0;
      W(yp) = y0;
      W(xq) = x1;
      W(yq) = y1;
      return 1;
    }
    if (a & b)
      return 0;
    u32 code = a ? a : b;
    s32 x, y;
    if (code & 3) {
      x = (s16)W(rect + ((code & 1) ? 0 : 4));
      y = y0 + multiply_divide(y1 - y0, x - x0, x1 - x0);
    } else {
      y = (s16)W(rect + ((code & 4) ? 2 : 6));
      x = x0 + multiply_divide(x1 - x0, y - y0, y1 - y0);
    }
    if (a) {
      x0 = x;
      y0 = y;
    } else {
      x1 = x;
      y1 = y;
    }
  }
}

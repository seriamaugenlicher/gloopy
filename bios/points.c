/* Point lists: pictures made of lines and curves.

   A point list is an array of halfwords: a header, a count of the halfwords
   that follow, then x,y pairs. A negative halfword where an x is expected is a
   marker (a colour or style change, or the start of a curve), not a point.
   lines.c draws a list, and shapes.c fills one. */
#include "bios.h"

/* A single-precision number, given as its bits, in 24.8 fixed point. The sign is
   ignored. */
static u32 float_to_fixed(u32 f) {
  s32 shift = ((f >> 23) & 255) - 127 - 15;
  u32 mant = (f & 0x7fffff) | 0x800000;
  if (shift >= 32 || shift <= -32)
    return 0;
  return shift >= 0 ? mant << shift : mant >> -shift;
}

/* sin(0) to sin(90) degrees, times 32768. */
static const u16 sine_table[91] = {
    0,     571,   1143,  1714,  2285,  2855,  3425,  3993,  4560,  5126,  5690,  6252,
    6812,  7371,  7927,  8480,  9032,  9580,  10125, 10668, 11207, 11743, 12275, 12803,
    13327, 13848, 14364, 14876, 15383, 15886, 16384, 16876, 17364, 17846, 18323, 18794,
    19260, 19720, 20173, 20621, 21062, 21497, 21926, 22347, 22762, 23170, 23571, 23964,
    24351, 24730, 25101, 25465, 25821, 26169, 26509, 26841, 27165, 27481, 27788, 28087,
    28377, 28659, 28932, 29196, 29451, 29697, 29935, 30163, 30381, 30591, 30791, 30982,
    31164, 31336, 31498, 31651, 31794, 31928, 32051, 32165, 32270, 32364, 32449, 32523,
    32588, 32643, 32688, 32723, 32748, 32763, 32767};

/* Negative results are one lower than the exact value, by definition. */
static s32 sine_of(s32 a) {
  a %= 360;
  if (a < 0)
    a += 360;
  if (a <= 90)
    return sine_table[a];
  if (a <= 180)
    return sine_table[180 - a];
  if (a <= 270)
    return -(s32)sine_table[a - 180] - 1;
  return -(s32)sine_table[360 - a] - 1;
}

/* Copy a point list with every point changed. `kind`: 0 move by a,b; 1 rotate by b
   degrees about the point at a; 2 scale by a,b about `centre`; 3 and 4 mirror x or
   y about a; 5 limit x to a and y to b. Markers are copied. Negative results become
   0, and the number of those is returned. */
static u32 transform_points(u32 src, u32 dst, s32 a, s32 b, u32 centre, u32 kind) {
  u32 count = W(src + 2), result = 0;
  W(dst) = W(src);
  W(dst + 2) = count;
  src += 4;
  dst += 4;
  s32 cx = 0, cy = 0, kx = 0, ky = 0, sin = 0, cos = 0;
  if (kind == 1) {
    cx = (s16)W(a);
    cy = (s16)W(a + 2);
    sin = sine_of(b);
    cos = sine_of(b + 90);
  }
  if (kind == 2) {
    cx = (s16)W(centre);
    cy = (s16)W(centre + 2);
    kx = float_to_fixed(a);
    ky = float_to_fixed(b);
  }
  for (u32 i = 0; i < count;) {
    s16 x = W(src);
    if (x < 0) {
      W(dst) = x;
      src += 2;
      dst += 2;
      i++;
      continue;
    }
    s32 y = (s16)W(src + 2), xx = x, yy = y;
    if (kind == 0) {
      xx += a;
      yy += b;
    } else if (kind == 1) {
      s32 dx = (s16)(x - cx), dy = (s16)(y - cy);
      xx = (s32)((u32)(2 * dx * cos - 2 * dy * sin) + ((u32)cx << 16));
      yy = (s32)((u32)(2 * dx * sin + 2 * dy * cos) + ((u32)cy << 16));
      if (xx < 0) {
        xx = 0;
        result++;
      }
      if (yy < 0) {
        yy = 0;
        result++;
      }
      xx = (u32)xx >> 16;
      yy = (u32)yy >> 16;
    } else if (kind == 2) {
      xx = cx + (s16)((u32)((x - cx) * kx) >> 8);
      yy = cy + (s16)((u32)((y - cy) * ky) >> 8);
    } else if (kind == 3)
      xx = 2 * a - x;
    else if (kind == 4)
      yy = 2 * a - y;
    else if (kind == 5) {
      if ((u32)xx > (u32)a)
        xx = a;
      if ((u32)yy > (u32)b)
        yy = b;
    }
    if (kind != 1 && kind != 5) {
      if (xx < 0) {
        xx = 0;
        result++;
      }
      if (yy < 0) {
        yy = 0;
        result++;
      }
    }
    W(dst) = xx;
    W(dst + 2) = yy;
    if (kind == 5)
      result = yy;
    src += 4;
    dst += 4;
    i += 2;
  }
  return result;
}

u32 move_points(u32 src, u32 dst, s32 dx, s32 dy) {
  return transform_points(src, dst, dx, dy, 0, 0);
}

u32 rotate_points(u32 src, u32 dst, u32 centre, s32 degrees) {
  return transform_points(src, dst, centre, degrees, 0, 1);
}

u32 scale_points(u32 src, u32 dst, u32 factor_x, u32 factor_y, u32 centre) {
  return transform_points(src, dst, factor_x, factor_y, centre, 2);
}

u32 mirror_points_x(u32 src, u32 dst, s32 axis) {
  return transform_points(src, dst, axis, 0, 0, 3);
}

u32 mirror_points_y(u32 src, u32 dst, s32 axis) {
  return transform_points(src, dst, axis, 0, 0, 4);
}

u32 clamp_points(u32 src, u32 dst, u32 max_x, u32 max_y) {
  return transform_points(src, dst, max_x, max_y, 0, 5);
}

/* The smallest box {xmin, xmax, ymin, ymax} around a list; with `widen`, grow the
   box that is already there. */
void find_bounds(u32 list, u32 box, s32 widen) {
  s32 xmin = 32767, xmax = -32768, ymin = 32767, ymax = -32768;
  if (widen > 0) {
    xmin = (s16)W(box);
    xmax = (s16)W(box + 2);
    ymin = (s16)W(box + 4);
    ymax = (s16)W(box + 6);
  }
  s32 count = (s16)W(list + 2);
  for (s32 i = 0; i < count;) {
    s16 x = W(list + 4 + i * 2);
    if (x < 0) {
      i++;
      continue;
    }
    s16 y = W(list + 6 + i * 2);
    i += 2;
    if (x < xmin)
      xmin = x;
    if (x > xmax)
      xmax = x;
    if (y < ymin)
      ymin = y;
    if (y > ymax)
      ymax = y;
  }
  W(box) = xmin;
  W(box + 2) = xmax;
  W(box + 4) = ymin;
  W(box + 6) = ymax;
}

/* Replace each cubic curve by points at t = 0, step/64, 2*step/64... The weights are
   exact 20-bit integers, multiplied in two halves to stay within 32 bits. */
void expand_curves(u32 src, u32 dst, u32 step) {
  s32 count = (s16)W(src + 2);
  u32 out = dst + 4;
  W(dst) = W(src);
  u32 at = src + 4;
  s32 groups = count > 2 ? (count - 2 + 5) / 6 : 1;
  do {
    for (u32 t = 0; t < 64; t += step) {
      u32 q = 64 - t, coeff[4] = {q * q * q * 4, 3 * q * q * t * 4, 3 * q * t * t * 4,
                                  t * t * t * 4};
      for (u32 axis = 0; axis < 2; axis++) {
        u32 high = 0, low = 0;
        for (u32 j = 0; j < 4; j++) {
          u32 p = (s32)(s16)W(at + j * 4 + axis * 2);
          high += p * ((coeff[j] >> 12) << 4);
          low += p * (coeff[j] & 4095);
        }
        W(out) = (((high + (low >> 8)) >> 8) + 8) >> 4;
        out += 2;
      }
    }
    at += 12;
  } while (--groups > 0);
  W(out) = W(at);
  W(out + 2) = W(at + 2);
  out += 4;
  W(dst + 2) = (out - dst - 4) / 2;
}

/* Unpack a picture made of byte coordinates (y before x) into a point list, moved by
   dx,dy. A byte of 255 starts a new line; 254 starts curves and 253 ends them.
   Returns the address after the record, or 0 if there is none. */
u32 unpack_points(u32 src, u32 dst, s32 dx, s32 dy) {
  u32 first = B(src);
  if (!first)
    return 0;
  u32 end = src + 3 + (((u32)B(src + 1) << 8) | B(src + 2)), out = dst + 4;
  W(dst) = ((first >> 4) << 8) | (first & 15);
  src += 3;
  u32 curve = 0, points = 1;
  while (src < end) {
    for (u32 i = 0; i < points && src < end; i++) {
      u32 y = B(src++), x = B(src++);
      W(out) = x + dx;
      W(out + 2) = y + dy;
      out += 4;
    }
    if (src >= end)
      break;
    u32 marker = B(src);
    if (marker == 255) {
      src++;
      W(out) = 0x8001;
      out += 2;
      curve = 0;
      points = 1;
    } else if ((!curve && marker == 254) || (curve && marker != 253)) {
      if (!curve)
        src++;
      W(out) = 0x8002;
      out += 2;
      curve = 1;
      points = 3;
    } else {
      if (curve)
        src++;
      curve = 0;
      points = 1;
    }
  }
  W(dst + 2) = (out - dst - 4) / 2;
  return end;
}

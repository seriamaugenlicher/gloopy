/* Filling connected regions of an 8-bit-per-pixel picture. */
#include "bios.h"

/* Flood fill from one pixel, through neighbours that hold `old`. Rows still to be
   done are kept as x,y byte pairs growing down from `end`. The new value is a
   colour or, with `pattern`, a square tile of `side` pixels. With `boundary`,
   pixels of value 2 that touch the region are recoloured as well. */
static u32 flood_fill(u32 sx, u32 sy, u32 colour, u32 old, u32 base, s32 width,
                      s32 height, u32 end, u32 boundary, u32 pattern, u32 side) {
  if (!pattern && ((colour & 255) == (old & 255)))
    return 2;
  if (B(base + sx + (u16)sy * (u16)width) != (old & 255))
    return 1;
  u32 sp = end;
  u32 x = sx, y = sy;
  for (;;) {
    s32 left = x, right = x;
    u32 row = base + y * width;
    B(row + x) =
        pattern ? B(pattern + (y & (side - 1)) * side + (x & (side - 1))) : colour;
    while (left > 0 && B(row + left - 1) == (old & 255)) {
      left--;
      B(row + left) =
          pattern ? B(pattern + (y & (side - 1)) * side + (left & (side - 1))) : colour;
    }
    while (right < width - 1 && B(row + right + 1) == (old & 255)) {
      right++;
      B(row + right) = pattern
                           ? B(pattern + (y & (side - 1)) * side + (right & (side - 1)))
                           : colour;
    }
    if (boundary) {
      s32 at = left - 1;
      while (B(row + at) == 2)
        B(row + at--) = colour;
      at = right + 1;
      while (B(row + at) == 2)
        B(row + at++) = colour;
    }
    for (int dir = 1; dir >= -1; dir -= 2) {
      s32 yy = (s32)y + dir;
      if (yy < 0 || yy >= height)
        continue;
      u32 rr = base + yy * width, found = 0;
      for (s32 xx = left; xx <= right;) {
        if (B(rr + xx) != (old & 255)) {
          xx++;
          continue;
        }
        found = 1;
        while (xx < right && B(rr + xx + 1) == (old & 255))
          xx++;
        sp -= 2;
        B(sp) = xx;
        B(sp + 1) = yy;
        xx++;
      }
      if (boundary && !found && B(rr + left) != (colour & 255))
        for (s32 xx = left - 1; xx <= right + 1; xx++)
          if (B(rr + xx) == 2)
            B(rr + xx) = colour;
    }
    if (sp == end)
      return 0;
    x = B(sp);
    y = B(sp + 1);
    sp += 2;
  }
}

u32 fill_with_colour(u32 x, u32 y, u32 colour, u32 old, u32 base, s32 width, s32 height,
                     u32 end) {
  return flood_fill(x, y, colour, old, base, width, height, end, 0, 0, 0);
}

u32 fill_with_pattern(u32 x, u32 y, u32 pattern, u32 side, u32 base, s32 width,
                      s32 height, u32 end) {
  return flood_fill(x, y, 0, 0, base, width, height, end, 0, pattern, side & 255);
}

/* Fill several areas of 0 from a list: count, then x, y and colour for each. Stops at
   a start that is already filled, and returns how many are left. */
u32 fill_from_seeds(u32 record, u32 base, s32 width, s32 height, u32 end) {
  s32 n = (signed char)B(record++);
  do {
    u32 x = B(record++), y = B(record++), colour = B(record++);
    if (B(base + x + (u16)y * (u16)width))
      return n;
    flood_fill(x, y, colour, 0, base, width, height, end, 1, 0, 0);
  } while (--n > 0);
  return 0;
}

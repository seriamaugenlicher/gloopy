/* Straight lines, and point lists drawn as lines. */
#include "bios.h"

/* Set one pixel of a byte that holds two. */
void set_nibble(u32 address, u32 low, u32 colour) {
  u32 v = B(address);
  B(address) = low ? (v & 0xf0) | (colour & 15) : (v & 15) | ((colour & 15) << 4);
}

/* A line of max(|dx|,|dy|)+1 pixels from `start`, both ends included. On a tie the
   short axis does not step. `low` says that a 4-bit line starts in a low nibble. */
static u32 draw_line(u32 start, s32 dx, s32 dy, u32 colour, s32 pitch, u32 low,
                     u32 packed) {
  s32 ax = magnitude(dx), ay = magnitude(dy), sx = dx < 0 ? -1 : 1,
      sy = dy < 0 ? -1 : 1;
  s32 major = ax >= ay ? ax : ay, minor = ax >= ay ? ay : ax, error = 2 * minor - major;
  s32 pos = packed ? (s32)(low & 1) : 0;
  for (s32 i = 0; i <= major; i++) {
    if (packed)
      set_nibble(start + (pos >> 1), pos & 1, colour);
    else
      B(start + pos) = colour;
    if (ax >= ay) {
      pos += sx;
      if (error > 0) {
        pos += sy * pitch;
        error -= 2 * major;
      }
    } else {
      pos += sy * pitch;
      if (error > 0) {
        pos += sx;
        error -= 2 * major;
      }
    }
    error += 2 * minor;
  }
  return 2 * major;
}

u32 draw_line_8bpp(u32 start, s32 dx, s32 dy, u32 colour, s32 pitch) {
  return draw_line(start, dx, dy, colour, pitch, 0, 0);
}

u32 draw_line_4bpp(u32 start, s32 dx, s32 dy, u32 colour, s32 pitch, u32 low) {
  return draw_line(start, dx, dy, colour, pitch, low, 1);
}

static void plot(u32 base, s32 x, s32 y, u32 pitch, u32 height, u32 byte_pixels,
                 u32 colour) {
  if ((u32)y >= height || (u32)x >= (byte_pixels ? pitch : pitch * 2))
    return;
  if (byte_pixels)
    B(base + y * pitch + x) = colour;
  else
    set_nibble(base + y * pitch + x / 2, x & 1, colour);
}

/* Draw a point list. The header selects a 6-byte row of the colour table; a marker
   changes the colour and starts a new line. Pixels outside the bitmap are skipped. */
void draw_polyline(u32 list, u32 table, u32 base, u32 pitch, u32 height,
                   u32 byte_pixels) {
  u32 entry = table + (W(list) - 1) * 6, colour = B(entry + (W(list + 4) & 255));
  s32 count = (s16)W(list + 2), x = (s16)W(list + 6), y = (s16)W(list + 8);
  int fresh = 0;
  for (s32 i = 3; i < count;) {
    s16 nx = W(list + 4 + i * 2);
    if (nx < 0) {
      colour = B(entry + (nx & 255));
      fresh = 1;
      i++;
      continue;
    }
    s32 ny = (s16)W(list + 6 + i * 2);
    i += 2;
    if (fresh) {
      x = nx;
      y = ny;
      fresh = 0;
      continue;
    }
    s32 dx = nx - x, dy = ny - y, ax = magnitude(dx), ay = magnitude(dy),
        major = ax >= ay ? ax : ay, minor = ax >= ay ? ay : ax, error = -major;
    for (s32 j = 0; j < major; j++) {
      plot(base, x, y, pitch, height, byte_pixels, colour);
      error += 2 * minor;
      if (ax >= ay) {
        x += dx < 0 ? -1 : 1;
        if (error >= 0) {
          y += dy < 0 ? -1 : 1;
          error -= 2 * major;
        }
      } else {
        y += dy < 0 ? -1 : 1;
        if (error >= 0) {
          x += dx < 0 ? -1 : 1;
          error -= 2 * major;
        }
      }
    }
    x = nx;
    y = ny;
  }
  plot(base, x, y, pitch, height, byte_pixels, colour);
}

/* Filled shapes, from the point lists described in points.c.

   First each outline is drawn into a mask the size of the shape's rectangle:
   every outline pixel is noted, and pixels where the outline moves to another row
   also flip a "crossing" bit. Then the mask is read row by row: the parity of the
   crossings so far says whether a pixel is inside or outside.

   draw_strokes is for outlines stored another way, as chains of directions. */
#include "bios.h"

/* One outline pixel in a four-layer mask. Each pixel is a halfword with a nibble per
   layer: three bits of outline style and the crossing bit. A correction only flips
   the crossing bit. */
static u32 mark_layer_pixel(u32 mask, s32 width, s32 xmin, s32 ymin, s32 x, s32 y,
                            u32 layer, u32 style, u32 crossing, u32 correction) {
  u32 offset = 2 * ((y - ymin) * width + x - xmin) + (layer < 2 ? 1 : 0),
      shift = (layer & 1) * 4;
  u32 old = B(mask + offset);
  if (!correction)
    old = (old & ~(7 << shift)) | (style << shift);
  if (crossing)
    old ^= 8 << shift;
  B(mask + offset) = old;
  return offset;
}

/* Draw an outline into one layer of a mask. The header picks the layer, and markers
   change the outline style. Where the outline turns back up or down, the corner's
   crossing is flipped once more so that the parity stays right. */
u32 mark_layer_edges(u32 list, u32 mask, u32 rect) {
  u32 layer = W(list);
  layer = layer >= 1 && layer <= 3 ? layer - 1 : 3;
  s32 count = (s16)W(list + 2), style = W(list + 4) & 7, x = (s16)W(list + 6),
      y = (s16)W(list + 8), firsty = y, lastdifferent = y;
  for (s32 i = 3; i < count;) {
    s16 xx = W(list + 4 + i * 2);
    if (xx < 0) {
      i++;
      continue;
    }
    s16 yy = W(list + 6 + i * 2);
    if (yy != firsty)
      lastdifferent = yy;
    i += 2;
  }
  s32 previous = firsty > lastdifferent   ? 1
                 : firsty < lastdifferent ? -1
                                          : 0,
      currentstyle = style;
  u32 result = 0;
  s32 xmin = (s16)W(rect), ymin = (s16)W(rect + 4), width = (s16)W(rect + 2) - xmin + 1;
  for (s32 i = 3; i < count;) {
    s16 qx = W(list + 4 + i * 2);
    if (qx < 0) {
      style = qx & 7;
      i++;
      continue;
    }
    s32 qy = (s16)W(list + 6 + i * 2);
    i += 2;
    s32 dx = qx - x, dy = qy - y, ax = magnitude(dx), ay = magnitude(dy),
        major = ax >= ay ? ax : ay, minor = ax >= ay ? ay : ax,
        dir = dy > 0   ? 1
              : dy < 0 ? -1
                       : 0;
    if (!major)
      continue;
    if (dir && previous && dir != previous)
      result =
          mark_layer_pixel(mask, width, xmin, ymin, x, y, layer, currentstyle, 1, 1);
    s32 px = x, py = y, error = major;
    for (s32 j = 1; j <= major; j++) {
      s32 oldy = py;
      if (ax >= ay)
        px += dx < 0 ? -1 : 1;
      else
        py += dy < 0 ? -1 : 1;
      error += 2 * minor;
      if (error >= 2 * major) {
        if (ax >= ay)
          py += dy < 0 ? -1 : 1;
        else
          px += dx < 0 ? -1 : 1;
        error -= 2 * major;
      }
      result = mark_layer_pixel(mask, width, xmin, ymin, px, py, layer,
                                j == major ? style : currentstyle, py != oldy, 0);
    }
    x = qx;
    y = qy;
    currentstyle = style;
    if (dir)
      previous = dir;
  }
  return result;
}

/* The same for a mask of one byte per pixel: bit 0 is the outline, bit 3 a crossing. */
static u32 mark_pixel(u32 mask, s32 width, s32 xmin, s32 ymin, s32 x, s32 y,
                      u32 crossing, u32 correction) {
  u32 off = (u16)width * (u16)y + x - xmin - (u16)width * (u16)ymin;
  u32 v = B(mask + off);
  if (!correction)
    v |= 1;
  if (crossing)
    v ^= 8;
  B(mask + off) = v;
  return off;
}

/* The outline of a plain list of points, without markers, into a byte mask. */
u32 mark_edges(u32 list, u32 mask, u32 rect) {
  s32 count = (s16)W(list + 2), x = (s16)W(list + 4), y = (s16)W(list + 6), first = y,
      last = y;
  for (s32 i = 2; i < count; i += 2)
    if ((s16)W(list + 6 + i * 2) != first)
      last = (s16)W(list + 6 + i * 2);
  s32 previous = first > last ? 1 : first < last ? -1 : 0;
  s32 xmin = (s16)W(rect), ymin = (s16)W(rect + 4), width = (s16)W(rect + 2) - xmin + 1;
  u32 result = 0;
  for (s32 i = 2; i < count; i += 2) {
    s32 qx = (s16)W(list + 4 + i * 2), qy = (s16)W(list + 6 + i * 2), dx = qx - x,
        dy = qy - y;
    s32 ax = dx < 0 ? -dx : dx, ay = dy < 0 ? -dy : dy, major = ax >= ay ? ax : ay,
        minor = ax >= ay ? ay : ax;
    s32 dir = dy > 0 ? 1 : dy < 0 ? -1 : 0;
    if (!major)
      continue;
    if (dir && previous && dir != previous)
      result = mark_pixel(mask, width, xmin, ymin, x, y, 1, 1);
    s32 px = x, py = y, error = major;
    for (s32 j = 1; j <= major; j++) {
      s32 oldy = py;
      if (ax >= ay)
        px += dx < 0 ? -1 : 1;
      else
        py += dy < 0 ? -1 : 1;
      error += 2 * minor;
      if (error >= 2 * major) {
        if (ax >= ay)
          py += dy < 0 ? -1 : 1;
        else
          px += dx < 0 ? -1 : 1;
        error -= 2 * major;
      }
      result = mark_pixel(mask, width, xmin, ymin, px, py, py != oldy, 0);
    }
    x = qx;
    y = qy;
    if (dir)
      previous = dir;
  }
  return result;
}

/* Draw a whole path into a byte mask. Marker 0x8001 ends one outline and starts the
   next; 0x8002 is followed by the two controls and the end of a curve. The last
   halfword of the list never starts a new item. Returns the number of halfwords
   used. `curve` and `temp` are work space, and so are 16 bytes of on-chip RAM. */
u32 mark_path_edges(u32 list, u32 unused, u32 mask, u32 unused2, u32 rect, u32 curve,
                    u32 temp) {
  (void)unused;
  (void)unused2;
  u32 count = W(list + 2), i = 0, out = temp + 4;
  u32 boundary = count ? count - 1 : 0;
  while (i < boundary) {
    u32 x = W(list + 4 + i * 2);
    i++;
    if (x == 0x8001) {
      W(temp + 2) = (out - temp - 4) / 2;
      mark_edges(temp, mask, rect);
      out = temp + 4;
    } else if (x == 0x8002) {
      u16 input[10], output[20];
      input[0] = 0;
      input[1] = 8;
      input[2] = W(list + i * 2 - 2);
      input[3] = W(list + i * 2);
      for (u32 j = 0; j < 6; j++)
        input[j + 4] = W(list + 4 + (i + j) * 2);
      for (u32 j = 0; j < 4; j++) {
        W(CHIP_RAM + 0x3f0 + j * 2) = input[8 - j * 2];
        W(CHIP_RAM + 0x3f8 + j * 2) = input[9 - j * 2];
      }
      expand_curves((u32)input, (u32)output, 8);
      for (u32 j = 0; j < 18; j++)
        W(curve + j * 2) = output[j + 2];
      for (u32 j = 2; j < 18; j++) {
        W(out) = output[j + 2];
        out += 2;
      }
      i += 6;
    } else {
      W(out) = x;
      W(out + 2) = W(list + 4 + i * 2);
      out += 4;
      i++;
    }
  }
  W(temp + 2) = (out - temp - 4) / 2;
  mark_edges(temp, mask, rect);
  return i + 2;
}

/* Paint a four-layer mask into an 8-bit bitmap at `pos`, cut off at the right and
   bottom. Layer 0 is in front. Each layer has eight bytes in the colour table: its
   inside, then seven outline styles. */
u32 paint_layers(u32 mask, u32 table, u32 rect, u32 dst, u32 pitch, u32 height,
                 u32 pos) {
  s32 width = (s16)W(rect + 2) - (s16)W(rect) + 1,
      rows = (s16)W(rect + 6) - (s16)W(rect + 4) + 1, x = (s16)W(pos),
      y = (s16)W(pos + 2);
  s32 w = width, h = rows;
  if (w > (s32)pitch - x)
    w = pitch - x;
  if (h > (s32)height - y)
    h = height - y;
  u32 result = 0;
  for (s32 r = 0; r < h; r++) {
    u32 parity = 0;
    for (s32 c = 0; c < w; c++) {
      u32 word = W(mask + (r * width + c) * 2), index = 0, transparent = 0;
      if (!word) {
        u32 l;
        for (l = 0; l < 4; l++)
          if (parity & (1 << l)) {
            index = l * 8;
            break;
          }
        if (l == 4)
          transparent = 1;
      } else {
        u32 k = 0;
        while (k < 3 && !((word >> (k * 4)) & 7))
          k++;
        for (u32 l = k; l < 4; l++)
          if (word & (8UL << (l * 4)))
            parity ^= 1 << l;
        u32 l;
        for (l = 0; l < k; l++)
          if (parity & (1 << l))
            break;
        index = l < k ? l * 8 : k * 8 + ((word >> (k * 4)) & 7);
      }
      result = transparent ? 0 : index;
      if (!transparent)
        B(dst + (u16)(y + r) * (u16)pitch + x + c) = B(table + index);
    }
  }
  return result;
}

/* The same with a square pattern inside; `side` is a power of two. */
void paint_shape_pattern(u32 mask, u32 colors, u32 rect, u32 dst, u32 pitch,
                         u32 pattern, u32 side) {
  s32 xmin = (s16)W(rect), ymin = (s16)W(rect + 4), width = (s16)W(rect + 2) - xmin + 1,
      rows = (s16)W(rect + 6) - ymin + 1;
  dst += (u16)pitch * (u16)ymin + xmin;
  u32 outline = B(colors);
  s32 h = rows, y = ymin;
  do {
    u32 parity = 0, d = dst;
    s32 w = width;
    do {
      u32 v = B(mask++);
      parity ^= (u32)(s32)(s8)v >> 1;
      if (v)
        B(mask - 1) = 0;
      if (v || parity) {
        u32 c = v && outline
                    ? outline
                    : B(pattern + (u16)(y & (side - 1)) * (u16)side + (d & (side - 1)));
        if (c)
          B(d) = c;
      }
      d++;
    } while (--w > 0);
    dst += pitch;
    y++;
  } while (--h > 0);
}

/* Draw strokes stored as directions: colour, number of strokes (0: a halfword
   follows), then for each stroke x, y and length in fields of `n` bits, and one
   3-bit direction per step. A length field of all ones is continued by the next. */
u32 draw_strokes(u32 record, u32 dst, u32 pitch, u32 n) {
  u32 colour = B(record++), count = B(record++);
  if (!count) {
    count = W(record);
    record += 2;
  }
  struct bits b = {record, 0, 0};
  u32 max = n == 32 ? 0xffffffff : ((1UL << n) - 1);
  static const s16 dx[] = {1, 0, -1, -1, -1, 0, 1, 1},
                   dy[] = {1, 1, 1, 0, -1, -1, -1, 0};
  while (count--) {
    u32 x = read_bits(&b, n), y = read_bits(&b, n), length = 0, v;
    do {
      v = read_bits(&b, n);
      length += v;
    } while (v == max);
    u32 p = dst + x + (u16)y * (u16)pitch;
    B(p) = colour;
    while (length--) {
      v = read_bits(&b, 3);
      p += dx[v] + dy[v] * pitch;
      B(p) = colour;
    }
  }
  return 0;
}

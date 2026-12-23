/* Copies between bitmaps of 4 and 8 bits per pixel, spans, and halving or
   doubling a 16-bit picture. In a 4-bit bitmap the high nibble is the left pixel. */
#include "bios.h"

/* 128x112 pixels to 256x224. */
void double_pixels(u32 src, u32 dst) {
  for (u32 y = 0; y < 112; y++)
    for (u32 x = 0; x < 128; x++) {
      u16 v = W(src + y * 512 + x * 2);
      u32 d = dst + y * 1024 + x * 4;
      W(d) = W(d + 2) = W(d + 512) = W(d + 514) = v;
    }
}

/* 256x224 pixels to 128x112, averaging each colour, written four times to fill a
   whole screen. */
void halve_pixels(u32 src, u32 dst) {
  for (u32 y = 0; y < 112; y++)
    for (u32 x = 0; x < 128; x++) {
      u32 s = src + y * 1024 + x * 4, v = 0;
      for (u32 bit = 0; bit < 15; bit += 5) {
        u32 sum = ((W(s) >> bit) & 31) + ((W(s + 2) >> bit) & 31) +
                  ((W(s + 512) >> bit) & 31) + ((W(s + 514) >> bit) & 31);
        v |= (sum >> 2) << bit;
      }
      u32 d = dst + y * 512 + x * 2;
      W(d) = W(d + 256) = W(d + 0xe000) = W(d + 0xe100) = v;
    }
}

void fill_span_4bpp(u32 dst, u32 count, u32 colour, u32 low) {
  for (u32 i = 0; i < count; i++)
    set_nibble(dst + ((low & 1) + i) / 2, ((low & 1) + i) & 1, colour);
}

u32 pack_8_to_4bpp(u32 src, u32 dst, u32 width, u32 skip, u32 dstskip, u32 rows) {
  do {
    for (u32 x = 0; x < width; x += 2) {
      B(dst++) = ((B(src) & 15) << 4) | (B(src + 1) & 15);
      src += 2;
    }
    src += skip;
    dst += dstskip;
  } while (--rows);
  return src;
}

/* Copy pixels other than 0. Each row is padded to four bytes. The position is the
   sum of two points. */
u32 blit_8_to_8bpp(u32 src, s32 width, s32 rows, u32 offset, u32 base, u32 pitch,
                   u32 anchor) {
  s32 x = (s16)W(offset) + (s16)W(anchor), y = (s16)W(offset + 2) + (s16)W(anchor + 2);
  u32 result = (s32)(s16)W(anchor);
  if (rows <= 0)
    rows = 1;
  for (s32 r = 0; r < rows; r++) {
    result = (s32)(s16)W(anchor);
    u32 dst = base + (u16)(y + r) * (u16)pitch + x;
    for (s32 col = 0; col < (width > 0 ? width : 1); col += 4) {
      u32 v = L(src);
      src += 4;
      if (v) {
        result = v >> 24;
        for (int k = 3; k >= 0; k--)
          if (col + k < (width > 0 ? width : 1)) {
            u32 c = (v >> (24 - 8 * k)) & 255;
            if (c)
              B(dst + col + k) = c;
          }
      }
    }
  }
  return result;
}

/* The same from 4-bit pixels, eight to a longword. */
void blit_4_to_8bpp(u32 src, u32 width, u32 rows, u32 pos, u32 base, u32 pitch,
                    u32 offset) {
  u32 x = W(pos) + W(offset), y = W(pos + 2) + W(offset + 2);
  for (u32 r = 0; r < rows; r++)
    for (u32 c = 0; c < width; c += 8) {
      u32 v = L(src);
      src += 4;
      for (u32 k = 0; k < 8 && c + k < width; k++) {
        u32 colour = (v >> (28 - 4 * k)) & 15;
        if (colour)
          B(base + (u16)(y + r) * (u16)pitch + x + c + k) = colour;
      }
    }
}

/* To a 4-bit bitmap. `pitch` is in pixels here. If fewer than four pixels are left
   in a row, two are drawn. */
void blit_8_to_4bpp(u32 src, u32 width, u32 rows, u32 pos, u32 base, u32 pitch,
                    u32 offset) {
  u32 x = W(pos) + W(offset), y = W(pos + 2) + W(offset + 2);
  for (u32 r = 0; r < rows; r++)
    for (u32 c = 0; c < width; c += 4) {
      u32 v = L(src);
      src += 4;
      for (u32 k = 0; k < (width - c >= 4 ? 4 : 2); k++) {
        u32 colour = (v >> (24 - 8 * k)) & 255;
        if (colour) {
          u32 p = (y + r) * pitch + x + c + k;
          set_nibble(base + p / 2, p & 1, colour);
        }
      }
    }
}

void blit_4_to_4bpp(u32 src, u32 width, u32 rows, u32 pos, u32 base, u32 pitch,
                    u32 offset) {
  u32 x = W(pos) + W(offset), y = W(pos + 2) + W(offset + 2);
  width = (width + 1) & ~1UL;
  for (u32 r = 0; r < rows; r++)
    for (u32 c = 0; c < width; c += 8) {
      u32 v = L(src);
      src += 4;
      for (u32 k = 0; k < 8 && c + k < width; k++) {
        u32 colour = (v >> (28 - 4 * k)) & 15;
        if (colour) {
          u32 p = (y + r) * pitch + x + c + k;
          set_nibble(base + p / 2, p & 1, colour);
        }
      }
    }
}

/* Copy part of an 8-bit picture into a 4-bit bitmap layer, where the layer is
   scrolled to now. */
void copy_to_bitmap_layer(u32 src, u32 pitch, u32 rows, u32 rect, u32 offset,
                          u32 layer) {
  u32 x0 = W(rect), x1 = W(rect + 2), y0 = W(rect + 4), end = y0 + rows;
  if (end > W(rect + 6))
    end = W(rect + 6);
  u32 dst = (u32)VRAM + (W(BM_SCROLLY + layer * 2) << 8) +
            ((W(BM_SCROLLX + layer * 2) + (W(BM_WIDTH + layer * 2) >> 8)) >> 1) +
            (W(offset) >> 1) + (W(offset + 2) << 8);
  for (u32 y = y0; y <= end; y++) {
    u32 s = src + y * pitch + x0, d = dst + (y - y0) * 256;
    for (u32 x = x0;; x += 4) {
      B(d++) = (B(s) << 4) + (B(s + 1) & 15);
      B(d++) = (B(s + 2) << 4) + (B(s + 3) & 15);
      s += 4;
      if (x + 4 > x1)
        break;
    }
  }
}

/* The high byte of 16-bit pixels, shifted down by 3 or 4 bits, plus `bias`. Rows run
   from right to left. */
u32 extract_channel(u32 src, u32 dst, s32 width, s32 rows, u32 bias, s32 selector) {
  if (rows <= 0)
    rows = 1;
  for (s32 y = 0; y < rows; y++)
    for (s32 x = width - 1;; x--) {
      B(dst + y * 256 + x) =
          (B(src + y * 512 + x * 2) >> (selector > 0 ? 3 : 4)) + bias;
      if (x <= 0)
        break;
    }
  return src + (rows - 1) * 512;
}
